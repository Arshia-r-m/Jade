# OTP only — TTGO T-Display

Standalone ESP-IDF project for two LilyGO T-Display variants. It uses
Jade's fonts and display layout. The build excludes wallet, signing,
network, debug RPC and PIN-server code. No wallet seed is needed.

| Board | Flash | ST7789 panel | Buttons |
| --- | --- | --- | --- |
| TTGO T-Display (ESP32) | 4 MB | 240×135 SPI | GPIO 35 and 0 |
| T-Display S3 (ESP32-S3) | 16 MB | 320×170 parallel | GPIO 14 and 0 |

![Simulated screens: PIN, home, OTP and settings](preview.png)

## Build and test

With ESP-IDF v5.5.5 installed for the chosen chip and `export.sh` sourced,
run `cd otp-only`. Disconnect any Jade hardware, identify the T-Display
serial port and set `PORT` to its path. Flashing replaces the bootloader,
partition table and app. Use the commands for your specific display.

**T-Display S3** (standard LCD, not AMOLED or Pro):

```sh
idf.py -B build-s3 -DIDF_TARGET=esp32s3 -DSDKCONFIG=sdkconfig.s3 build
idf.py -B build-s3 -DIDF_TARGET=esp32s3 -DSDKCONFIG=sdkconfig.s3 -p "$PORT" flash
```

**Original T-Display**:

```sh
idf.py -DIDF_TARGET=esp32 build
idf.py -DIDF_TARGET=esp32 -p "$PORT" flash
```

## Controls

- Tap either button to move, or hold one to scroll. Tap **both** to select.
- On first boot, set and confirm a **six-digit PIN**. Jade's digit-entry
  screen starts each digit randomly. Tap either button to change the value,
  both to accept. Select the erase symbol between 9 and 0 to go back.
  The sixth digit submits automatically.
- Upgrading from a password build? At **Old password** enter your existing
  password and hold both to submit, then set and confirm a PIN. The original
  record stays in place until the new encrypted vault is committed.
- In text entry, hold both to submit. `DEL` removes a character, `EXIT`
  cancels. Masked text fields reset the cursor to `A` after each character.
- Hold both to go back, or to lock from the OTP / Settings menu.
  Settings also has Lock now, Change PIN and a 1/2/5 minute idle lock.

## Try it with public test data

1. Select **OTP → + Add account → HOTP**, enter a short label, then enter
   the RFC 4226 Base32 test key `GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ`.
2. Confirm and open the account. Expect `755 224`. Tap both and select
   **Next code → Confirm**. Expect `287 082`.
3. Power cycle, try an incorrect PIN, then unlock with the correct
   one. The account should still show `287 082`.
4. For TOTP, set **Settings → Set UTC clock** after each power cycle.
   Enter a near-future UTC time as `YYYYMMDDhhmmss`, hold both, then tap
   both at that instant. The board has no battery-backed clock. The time
   survives locking. Check a test account across a 30-second rollover.

Up to 16 accounts, six digits, HMAC-SHA1. TOTP uses a 30-second period;
HOTP starts at counter zero and advances only on confirmation. Enter
unpadded uppercase Base32 keys (16–64 characters, no spaces).

## Storage and scope

This is a development build. Use test secrets. The vault is a single
AES-256-GCM record in a dedicated NVS partition. Its key is derived with
PBKDF2-HMAC-SHA256 (100,000 iterations, random 16-byte salt), with a new
random 12-byte nonce per write. The PIN is local; Jade's PIN server and
its attempt limits are not used. Anyone with a copy of the flash can try
the one million possible PINs offline. There is no PIN recovery or cloud backup.

## Host smoke test

With Mbed TLS 3.6 headers and `libmbedcrypto` on your compiler's search path:

```sh
cc -std=gnu11 -DJADE_OTP_ONLY -Imain -I../main/ui tests/smoke.c main/app.c \
  main/display.c main/vault.c ../main/ui/digit_entry.c ../main/fonts/DefaultFont.c \
  ../main/fonts/DejaVuSans24.c ../main/fonts/Ubuntu16.c ../main/fonts/jade_symbols_16x16.c \
  -lmbedcrypto -o build/otp-smoke
build/otp-smoke
TEST_LEGACY=1 build/otp-smoke
```

The test uses simulated buttons, time and flash. `DUMP_FRAMES=1` writes
the selected 240×135 RGB565 big-endian frames to stdout. Compile the host
test with `-DCONFIG_IDF_TARGET_ESP32S3=1` for the 320×170 S3 layout.
