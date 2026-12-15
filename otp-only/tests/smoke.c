// Host test: real UI, renderer and vault, scripted buttons and memory-backed NVS.
#include "board.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void app_main(void);

static sealed_t stored;
static uint64_t now;
static int writes;
static const char* script;
static const uint16_t* screen;
static uint16_t password_screen[WIDTH * HEIGHT];
static const char* test_pin = "012345";
#define PIN_KEYS "+>+>>+>>>+>>>>+>>>>>+"
static const char* test_secret = "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ";

void board_init(void) {}
void present(const uint16_t* pixels) { screen = pixels; }
uint64_t millis(void) { return now; }
void pause_ms(unsigned ms) { now += ms; }
load_result_t load(sealed_t* record)
{
    if (!getenv("TEST_LEGACY")) {
        return VAULT_EMPTY;
    }
    key_t_otp key;
    vault_t old = { .count = 1, .timeout_minutes = 2 };
    old.accounts[0].hotp = true;
    old.accounts[0].counter = 1;
    strcpy(old.accounts[0].name, "A");
    assert(set_secret(&old.accounts[0], test_secret));
    assert(derive(&key, "AAAAAAAA", (uint8_t[16]){ 1 }));
    assert(seal(record, &key, &old, (uint8_t[12]){ 1 }));
    return LEGACY;
}

// Start each digit at zero for reproducible button sequences.
void random_bytes(uint8_t* bytes, size_t length) { memset(bytes, length == 1 ? 0 : writes + 2, length); }

bool store(const sealed_t* record)
{
    stored = *record;
    ++writes;
    return true;
}

static void check_record(void)
{
    key_t_otp key;
    vault_t vault;
    assert(writes == (getenv("TEST_LEGACY") ? 1 : 3));
    assert(derive(&key, "AAAAAAAA", stored.salt));
    assert(!unseal(&vault, &key, &stored));
    assert(derive(&key, test_pin, stored.salt));
    assert(unseal(&vault, &key, &stored));
    assert(vault.count == 1 && vault.accounts[0].counter == 1);
    char code[7];
    assert(otp_code(vault.accounts, 0, code) && !strcmp(code, "287082"));
    stored.ciphertext[0] ^= 1;
    assert(!unseal(&vault, &key, &stored));
    const vault_t empty = { 0 };
    assert(!memcmp(&empty, &vault, sizeof(vault)));
}

event_t buttons(void)
{
    switch (*script++) {
    case '<':
        return PREV;
    case '>':
        return NEXT;
    case '+':
        return SELECT;
    case '-':
        return HOLD;
    case '!':
        now += 121000;
        return NONE;
    case 'P':
        memcpy(password_screen, screen, sizeof(password_screen));
        return buttons();
    case '=':
        assert(!memcmp(password_screen, screen, sizeof(password_screen)));
        return buttons();
    case 'U':
        assert(memcmp(password_screen, screen, sizeof(password_screen)));
        return buttons();
    case '#':
        if (getenv("DUMP_FRAMES")) {
            fwrite(screen, sizeof(*screen), WIDTH * HEIGHT, stdout);
        }
        return buttons();
    case '.':
        check_record();
        exit(0);
    default:
        abort();
    }
}

int main(void)
{
    account_t account = { .hotp = true };
    assert(!set_secret(&account, "ABCDE"));
    assert(!set_secret(&account, "AAAA0000AAAA0000"));
    assert(!set_secret(&account, "AAAAAAAAAAAAAAAAA"));
    assert(set_secret(&account, test_secret));
    char code[7];
    assert(otp_code(&account, 0, code) && !strcmp(code, "755224")); // RFC 4226
    account.hotp = false;
    assert(otp_code(&account, 59, code) && !strcmp(code, "287082")); // RFC 6238, six digits
    assert(otp_code(&account, 1111111109, code) && !strcmp(code, "081804"));

    if (getenv("TEST_LEGACY")) {
        // Wrong old password, cancel PIN creation, then migrate and unlock.
        script = ">++++++++-++++++++--++++++++-" PIN_KEYS PIN_KEYS "-P" PIN_KEYS "U.";
        app_main();
        return 1;
    }
    // Mismatched confirmation must not save. Exercise backspace and leading zero.
    char events[2048] = "#" PIN_KEYS "++++++>+<+" PIN_KEYS PIN_KEYS "#>+#-<++>++-";
    for (const char* c = test_secret; *c; ++c) {
        const char* alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
        for (int i = 0; i < strchr(alphabet, *c) - alphabet; ++i) {
            strcat(events, ">");
        }
        strcat(events, "+");
    }
    // Save, display HOTP, advance, lock, attempt wrong password, unlock, idle-lock.
    strcat(events, "->++#+<+>+---P#++++++=" PIN_KEYS "U!=.");
    script = events;
    app_main();
    return 1;
}
