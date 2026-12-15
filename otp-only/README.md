# OTP only — TTGO T-Display

Standalone ESP-IDF project for the **original ESP32 TTGO/LilyGO T-Display**
(4 MB flash, 240×135 ST7789, GPIO 35 and 0). It uses Jade's fonts and
display layout. The build excludes wallet, signing, network, debug RPC and
PIN-server code. No wallet seed is needed.

![Simulated screens: password, home, OTP and settings](preview.png)

## Build and test

With the ESP-IDF v5.5.5 ESP32 tools installed and `export.sh` sourced:

```sh
cd otp-only
idf.py build
```

Disconnect any Jade hardware. With only the **original T-Display** connected,
identify its serial port and run `idf.py -p <T-DISPLAY-PORT> flash` from
this directory. This replaces the bootloader, partition table and app.
The T-Display S3 uses different hardware.

## Controls

- Tap either button to move, or hold one to scroll. Tap **both** to select.
- In text entry, hold both to submit. `DEL` removes a character, `EXIT`
  cancels. Masked fields reset the cursor to `A` after each character.
- On first boot, create and repeat a password (8–32 uppercase letters or
  digits). Subsequent boots prompt for that password.
- Hold both to go back, or to lock from the OTP / Settings menu.
  Settings also has Lock now, password change and a 1/2/5 minute idle lock.

## Try it with public test data

1. Select **OTP → + Add account → HOTP**, enter a short label, then enter
   the RFC 4226 Base32 test key `GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ`.
2. Confirm and open the account. Expect `755 224`. Tap both and select
   **Next code → Confirm**. Expect `287 082`.
3. Power cycle, try an incorrect password, then unlock with the correct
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
random 12-byte nonce per write. There is no password recovery or cloud
backup. An ordinary development board has no protection here against
firmware replacement, offline password guessing or flash rollback.

## Host smoke test

With Mbed TLS 3.6 headers and `libmbedcrypto` on your compiler's search path:

```sh
cc -std=gnu11 -Imain tests/smoke.c main/app.c main/display.c main/vault.c \
  ../main/fonts/DefaultFont.c ../main/fonts/DejaVuSans24.c -lmbedcrypto -o /tmp/otp-smoke
/tmp/otp-smoke
```

The test uses simulated buttons, time and flash. `DUMP_FRAMES=1` writes
the selected 240×135 RGB565 big-endian frames to stdout.
