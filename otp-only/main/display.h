#pragma once

#include "board.h"

enum { INK = 0x0863, SLATE = 0x1926, WHITE = 0xf7df, MINT = 0x5755, MUTED = 0x9d58, AMBER = 0xfdad };

void rect(int x, int y, int w, int h, uint16_t color);
void text(int center, int y, int size, uint16_t color, const char* str);
void begin(const char* title);
void finish(const char* hint);
