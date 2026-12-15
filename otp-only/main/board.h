#pragma once

#include "vault.h"

#ifdef ESP_PLATFORM
#include <sdkconfig.h>
#endif

#ifdef CONFIG_IDF_TARGET_ESP32S3
#define WIDTH 320
#define HEIGHT 170
#else
#define WIDTH 240
#define HEIGHT 135
#endif

typedef enum { NONE, PREV, NEXT, SELECT, HOLD, EXPIRED } event_t;
typedef enum { VAULT_EMPTY, LEGACY, LOADED, FAULT } load_result_t;

void board_init(void);
void present(const uint16_t* pixels);
event_t buttons(void);
uint64_t millis(void);
void pause_ms(unsigned ms);
void random_bytes(uint8_t* bytes, size_t length);
load_result_t load(sealed_t* record);
bool store(const sealed_t* record);
