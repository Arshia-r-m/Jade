#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ACCOUNT_LIMIT 16
#define SECRET_CHARS 64
#define PASSWORD_CHARS 32
#define NAME_CHARS 14

typedef struct {
    uint64_t counter;
    char name[NAME_CHARS + 1];
    uint8_t secret[40];
    uint8_t length;
    bool hotp;
} account_t;

typedef struct {
    account_t accounts[ACCOUNT_LIMIT];
    uint8_t count;
    uint8_t timeout_minutes;
} vault_t;

typedef struct {
    uint8_t salt[16];
    uint8_t bytes[32];
} key_t_otp;

typedef struct {
    uint8_t salt[16];
    uint8_t nonce[12];
    uint8_t ciphertext[sizeof(vault_t)];
    uint8_t tag[16];
} sealed_t;

void wipe(void* data, size_t length);
bool derive(key_t_otp* key, const char* password, const uint8_t salt[16]);
bool seal(sealed_t* out, const key_t_otp* key, const vault_t* vault, const uint8_t nonce[12]);
bool unseal(vault_t* vault, const key_t_otp* key, const sealed_t* in);
bool set_secret(account_t* account, const char* base32);
bool otp_code(const account_t* account, uint64_t seconds, char code[7]);
