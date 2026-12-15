#include "display.h"
#include "pin.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static sealed_t record;
static vault_t vault;
static key_t_otp key;
static load_result_t state;
static bool unlocked;
static uint64_t last_input, clock_base, clock_set_ms;
static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

static uint64_t seconds(void) { return clock_base ? clock_base + (millis() - clock_set_ms) / 1000 : 0; }

static void message(const char* title, const char* detail)
{
    begin(title);
    text(120, 53, 2, WHITE, detail);
    finish("");
}

static void notice(const char* detail)
{
    message("OTP", detail);
    pause_ms(1500);
}

static void lock(void)
{
    unlocked = false;
    wipe(&key, sizeof(key));
    wipe(&vault, sizeof(vault));
}

// A timeout unwinds every nested menu, including partially entered credentials.
static event_t wait_event(bool tick)
{
    const uint64_t before = seconds();
    for (;;) {
        const uint64_t now = millis();
        const unsigned limit = unlocked ? vault.timeout_minutes : 2;
        if (now - last_input >= limit * 60000ULL) {
            lock();
            return EXPIRED;
        }
        const event_t event = buttons();
        if (event != NONE) {
            last_input = now;
            return event;
        }
        if (tick && seconds() != before) {
            return NONE;
        }
        pause_ms(8);
    }
}

static int move(int i, int count, event_t event) { return (i + count + (event == NEXT ? 1 : -1)) % count; }

uint8_t get_uniform_random_byte(uint8_t limit)
{
    uint8_t byte;
    do {
        random_bytes(&byte, 1);
    } while (byte >= 256 - 256 % limit);
    return byte % limit;
}

int pin_event(void)
{
    switch (wait_event(false)) {
    case PREV: return GUI_WHEEL_LEFT_EVENT;
    case NEXT: return GUI_WHEEL_RIGHT_EVENT;
    case SELECT: return PIN_CLICK;
    default: return PIN_CANCEL;
    }
}

static int menu(const char* title, const char* const* items, int count, int i)
{
    while (unlocked) {
        begin(title);
        if (count > 2) {
            text(120, 27, 1, MUTED, items[(i + count - 1) % count]);
        }
        rect(6, 45, 228, 35, SLATE);
        rect(6, 45, 3, 35, MINT);
        text(120, 50, 2, WHITE, items[i]);
        if (count > 1) {
            text(120, 89, 1, MUTED, items[(i + 1) % count]);
        }
        finish("Both: select     Hold both: back");
        const event_t event = wait_event(false);
        if (event == HOLD || event == EXPIRED) {
            return -1;
        }
        if (event == SELECT) {
            return i;
        }
        i = move(i, count, event);
    }
    return -1;
}

static bool confirm(const char* question)
{
    const char* choices[] = { "Cancel", "Confirm" };
    return menu(question, choices, 2, 0) == 1;
}

static bool enter(const char* title, const char* chars, char* out, size_t min, size_t max, bool masked)
{
    const int n = strlen(chars);
    int cursor = 0;
    size_t len = 0;
    out[0] = 0;
    for (;;) {
        begin(title);
        if (masked) {
            char count[24];
            snprintf(count, sizeof(count), "%u / %u characters", (unsigned)len, (unsigned)max);
            text(120, 29, 1, WHITE, count);
            for (size_t j = 0; j < len && j < 32; ++j) {
                rect(120 - (int)(len < 32 ? len : 32) * 3 + j * 6, 47, 4, 4, MINT);
            }
        } else {
            text(120, 28, 2, WHITE, out);
        }
        rect(97, 63, 46, 35, MINT);
        for (int j = -2; j <= 2; ++j) {
            const int pos = (cursor + n + 2 + j) % (n + 2);
            const char ch[] = { pos < n ? chars[pos] : 0, 0 };
            const char* label = pos == n ? "DEL" : pos == n + 1 ? "EXIT" : ch;
            text(120 + 46 * j, pos < n ? 68 : 75, pos < n ? 2 : 1, j ? MUTED : INK, label);
        }
        finish("Both: type     Hold both: done");
        const event_t event = wait_event(false);
        if (event == EXPIRED) {
            return false;
        }
        if (event == HOLD) {
            if (!len) {
                return false;
            }
            if (len >= min) {
                return true;
            }
            notice("Too short");
        } else if (event == SELECT) {
            if (cursor == n + 1) {
                return false;
            }
            if (cursor == n) {
                if (len) {
                    out[--len] = 0;
                }
            } else if (len < max) {
                out[len++] = chars[cursor];
                out[len] = 0;
                if (masked) {
                    cursor = 0;
                }
            }
        } else {
            cursor = move(cursor, n + 2, event);
        }
    }
}

static bool save(void)
{
    sealed_t next;
    uint8_t nonce[12];
    random_bytes(nonce, sizeof(nonce));
    if (!seal(&next, &key, &vault, nonce) || !store(&next)) {
        lock();
        notice("Save failed");
        return false;
    }
    record = next;
    state = LOADED;
    return true;
}

static bool enter_pin(const char* title, char pin[DIGIT_ENTRY_SIZE + 1])
{
    digit_entry_t entry = { .entry_type = DIGIT_ENTRY_PIN, .initial_state = RANDOM, .digits_shown = false };
    make_digit_entry_activity(&entry, title, NULL);
    const bool complete = run_digit_entry_loop(&entry);
    if (complete) {
        // Keep leading zeroes, including when the PIN is 000000.
        for (size_t i = 0; i < DIGIT_ENTRY_SIZE; ++i) {
            pin[i] = '0' + entry.digit[i];
        }
        pin[DIGIT_ENTRY_SIZE] = 0;
    }
    wipe(&entry, sizeof(entry));
    return complete;
}

static bool new_pin(void)
{
    char pin[DIGIT_ENTRY_SIZE + 1], repeat[DIGIT_ENTRY_SIZE + 1];
    bool ok = false;
    if (enter_pin("Enter New PIN", pin) && enter_pin("Confirm PIN", repeat)) {
        if (strcmp(pin, repeat)) {
            notice("No match");
        } else {
            message("PIN", "Saving...");
            uint8_t salt[16];
            random_bytes(salt, sizeof(salt));
            ok = derive(&key, pin, salt) && save();
            if (!ok) {
                lock();
            }
        }
    }
    wipe(pin, sizeof(pin));
    wipe(repeat, sizeof(repeat));
    return ok;
}

static bool login(void)
{
    last_input = millis();
    if (state == VAULT_EMPTY) {
        vault.timeout_minutes = 2;
        return new_pin();
    }
    char password[PASSWORD_CHARS + 1];
    bool ok = false;
    const bool legacy = state == LEGACY;
    if (legacy ? enter("Old password", alphabet, password, 8, PASSWORD_CHARS, true)
               : enter_pin("Unlock Jade", password)) {
        message("OTP", "Unlocking...");
        ok = derive(&key, password, record.salt) && unseal(&vault, &key, &record);
        if (!ok) {
            lock();
            notice("Unlock failed");
        }
    }
    wipe(password, sizeof(password));
    return ok && (!legacy || new_pin());
}

static void set_clock(void)
{
    char date[15];
    if (!enter("UTC YYYYMMDDhhmmss", "0123456789", date, 14, 14, false)) {
        return;
    }
    struct tm tm = { 0 };
    if (sscanf(date, "%4d%2d%2d%2d%2d%2d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec)
            != 6
        || tm.tm_year < 2020 || tm.tm_year > 2099) {
        notice("Invalid date");
        return;
    }
    tm.tm_year -= 1900;
    tm.tm_mon--;
    // The device runs in UTC. Reject impossible dates normalized by mktime.
    const time_t epoch = mktime(&tm);
    char check[15];
    if (epoch < 0 || !strftime(check, sizeof(check), "%Y%m%d%H%M%S", &tm) || strcmp(check, date)) {
        notice("Invalid date");
        return;
    }
    char stamp[24];
    strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &tm);
    message("Set UTC clock", stamp);
    finish("Both: start     Hold both: cancel");
    if (wait_event(false) == SELECT) {
        clock_set_ms = millis();
        clock_base = epoch;
    }
}

static void add_account(void)
{
    if (vault.count == ACCOUNT_LIMIT) {
        notice("Vault full");
        return;
    }
    const char* types[] = { "TOTP", "HOTP" };
    const int type = menu("6 digits / SHA-1", types, 2, 0);
    account_t account = { .hotp = type == 1 };
    char secret[SECRET_CHARS + 1];
    if (type < 0 || !enter("Account name", alphabet, account.name, 1, NAME_CHARS, false)) {
        return;
    }
    for (int i = 0; i < vault.count; ++i) {
        if (!strcmp(vault.accounts[i].name, account.name)) {
            notice("Name in use");
            return;
        }
    }
    if (enter("Base32 key (16+)", "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567", secret, 16, SECRET_CHARS, true)) {
        if (!set_secret(&account, secret)) {
            notice("Invalid key");
        } else if (confirm("Save account?")) {
            vault.accounts[vault.count++] = account;
            save();
        }
    }
    wipe(secret, sizeof(secret));
    wipe(&account, sizeof(account));
}

static void show_code(int i)
{
    account_t* account = &vault.accounts[i];
    while (unlocked) {
        const uint64_t now = seconds();
        if (!account->hotp && !now) {
            message("TOTP", "Set UTC clock");
            finish("Both: set time    Hold both: back");
            if (wait_event(false) != SELECT) {
                return;
            }
            set_clock();
            continue;
        }
        char code[7], spaced[8], status[32];
        if (!otp_code(account, now, code)) {
            notice("Code error");
            return;
        }
        snprintf(spaced, sizeof(spaced), "%.3s %.3s", code, code + 3);
        begin(account->name);
        text(120, 32, 3, WHITE, spaced);
        wipe(code, sizeof(code));
        wipe(spaced, sizeof(spaced));
        if (account->hotp) {
            snprintf(status, sizeof(status), "Counter: %llu", (unsigned long long)account->counter);
        } else {
            const unsigned left = 30 - now % 30;
            rect(15, 85, 210, 3, SLATE);
            rect(15, 85, left * 7, 3, left <= 5 ? AMBER : MINT);
            snprintf(status, sizeof(status), "%u s left", left);
        }
        text(120, 95, 1, MUTED, status);
        finish("Both: options    Hold both: back");
        const event_t event = wait_event(!account->hotp);
        if (event == HOLD || event == EXPIRED) {
            return;
        }
        if (event != SELECT) {
            continue;
        }
        const char* actions[] = { "Back", "Delete", "Next code" };
        const int action = menu(account->name, actions, account->hotp ? 3 : 2, 0);
        if (action == 1 && confirm("Delete account?")) {
            memmove(account, account + 1, (vault.count - i - 1) * sizeof(*account));
            wipe(&vault.accounts[--vault.count], sizeof(*account));
            save();
            return;
        }
        if (action == 2 && account->counter < UINT64_MAX && confirm("Advance counter?")) {
            ++account->counter;
            save();
        }
    }
}

static void accounts(void)
{
    int index = 0;
    while (unlocked) {
        const char* names[ACCOUNT_LIMIT + 1];
        for (int i = 0; i < vault.count; ++i) {
            names[i] = vault.accounts[i].name;
        }
        names[vault.count] = "+ Add account";
        index = menu("OTP", names, vault.count + 1, index);
        if (index < 0) {
            return;
        }
        if (index == vault.count) {
            add_account();
        } else {
            show_code(index);
        }
    }
}

static void settings(void)
{
    int index = 0;
    while (unlocked) {
        char timeout[24];
        snprintf(timeout, sizeof(timeout), "Lock in %u min", vault.timeout_minutes);
        const char* items[] = { "Set UTC clock", timeout, "Change PIN", "Lock now" };
        index = menu("Settings", items, 4, index);
        if (index == 0) {
            set_clock();
        } else if (index == 1) {
            const char* times[] = { "1 minute", "2 minutes", "5 minutes" };
            const int minutes[] = { 1, 2, 5 };
            const int selected = menu("Auto-lock", times, 3, 0);
            if (selected >= 0) {
                vault.timeout_minutes = minutes[selected];
                save();
            }
        } else if (index == 2) {
            if (new_pin()) {
                lock();
            }
        } else {
            if (index == 3) {
                lock();
            }
            return;
        }
    }
}

void app_main(void)
{
    setenv("TZ", "UTC0", 1);
    tzset();
    board_init();
    state = load(&record);
    if (state == FAULT) {
        message("Storage error", "Cannot load vault");
        return;
    }
    for (;;) {
        lock();
        if (!login()) {
            continue;
        }
        unlocked = true;
        last_input = millis();
        int tab = 0;
        while (unlocked) {
            const char* tabs[] = { "OTP", "Settings" };
            tab = menu("Unlocked", tabs, 2, tab);
            if (tab == 0) {
                accounts();
            } else if (tab == 1) {
                settings();
            } else {
                lock();
            }
        }
    }
}
