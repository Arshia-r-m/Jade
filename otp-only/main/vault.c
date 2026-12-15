#include "vault.h"

#include <mbedtls/gcm.h>
#include <mbedtls/md.h>
#include <mbedtls/pkcs5.h>
#include <mbedtls/platform_util.h>
#include <stdio.h>
#include <string.h>

static const uint8_t context[] = "jade-otp-only-v1";

void wipe(void* data, size_t length) { mbedtls_platform_zeroize(data, length); }

bool derive(key_t_otp* key, const char* password, const uint8_t salt[16])
{
    memcpy(key->salt, salt, sizeof(key->salt));
    return mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256, (const uint8_t*)password, strlen(password), key->salt,
               sizeof(key->salt), 100000, sizeof(key->bytes), key->bytes)
        == 0;
}

bool seal(sealed_t* out, const key_t_otp* key, const vault_t* vault, const uint8_t nonce[12])
{
    memcpy(out->salt, key->salt, sizeof(out->salt));
    memcpy(out->nonce, nonce, sizeof(out->nonce));
    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    const bool ok = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key->bytes, 256) == 0
        && mbedtls_gcm_crypt_and_tag(&gcm, MBEDTLS_GCM_ENCRYPT, sizeof(*vault), out->nonce, sizeof(out->nonce), context,
               sizeof(context), (const uint8_t*)vault, out->ciphertext, sizeof(out->tag), out->tag)
            == 0;
    mbedtls_gcm_free(&gcm);
    return ok;
}

bool unseal(vault_t* vault, const key_t_otp* key, const sealed_t* in)
{
    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    const bool ok = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key->bytes, 256) == 0
        && mbedtls_gcm_auth_decrypt(&gcm, sizeof(*vault), in->nonce, sizeof(in->nonce), context, sizeof(context),
               in->tag, sizeof(in->tag), in->ciphertext, (uint8_t*)vault)
            == 0;
    mbedtls_gcm_free(&gcm);
    if (!ok || vault->count > ACCOUNT_LIMIT || !vault->timeout_minutes) {
        wipe(vault, sizeof(*vault));
        return false;
    }
    return true;
}

// Unpadded RFC 4648 Base32, including verification of unused bits.
bool set_secret(account_t* account, const char* base32)
{
    const char* alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
    const size_t len = strlen(base32);
    if (len < 16 || len > SECRET_CHARS) {
        return false;
    }
    unsigned bits = 0, bytes = 0;
    uint32_t buffer = 0;
    for (size_t i = 0; i < len; ++i) {
        const char* p = strchr(alphabet, base32[i]);
        if (!p) {
            return false;
        }
        buffer = (buffer << 5) | (unsigned)(p - alphabet);
        bits += 5;
        if (bits >= 8) {
            bits -= 8;
            account->secret[bytes++] = (uint8_t)(buffer >> bits);
        }
    }
    if (bits >= 5 || (buffer & ((1U << bits) - 1))) {
        return false;
    }
    account->length = bytes;
    return true;
}

bool otp_code(const account_t* account, uint64_t seconds, char code[7])
{
    uint64_t counter = account->hotp ? account->counter : seconds / 30;
    uint8_t message[8], digest[20];
    for (int i = 7; i >= 0; --i) {
        message[i] = (uint8_t)counter;
        counter >>= 8;
    }
    if (!account->length || account->length > sizeof(account->secret)
        || mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA1), account->secret, account->length, message,
            sizeof(message), digest)) {
        return false;
    }
    const uint8_t* p = digest + (digest[19] & 15);
    const unsigned value = ((p[0] & 127) << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
    wipe(digest, sizeof(digest));
    return snprintf(code, 7, "%06u", value % 1000000) == 6;
}
