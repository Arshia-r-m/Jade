#include "display.h"
#include <stdlib.h>

extern const unsigned char tft_DefaultFont[], tft_Dejavu24[];
static uint16_t* pixels;

// Keep the 240x135 content grid centered, extending the background and footer
// to the edges of the larger S3 panel.
#define LEFT ((WIDTH - 240) / 2)
#define TOP ((HEIGHT - 135) / 2)

void rect(int x, int y, int w, int h, uint16_t color)
{
    x += LEFT;
    y += TOP;
    const uint16_t rgb = __builtin_bswap16(color);
    for (int j = y; j < y + h && j < HEIGHT; ++j) {
        for (int i = x; i < x + w && i < WIDTH; ++i) {
            if (j >= 0 && i >= 0) {
                pixels[j * WIDTH + i] = rgb;
            }
        }
    }
}

// Jade proportional fonts: six-byte glyph header followed by packed bitmap.
static const uint8_t* glyph(const uint8_t* font, char ch)
{
    const uint8_t* p = font + 4;
    while (*p != 0xff && *p != ch) {
        p += 6 + (p[2] * p[3] + 7) / 8;
    }
    return *p == 0xff ? font + 4 : p;
}

void text(int center, int y, int size, uint16_t color, const char* str)
{
    const uint8_t* font = size == 1 ? tft_DefaultFont : tft_Dejavu24;
    const int scale = size == 3 ? 2 : 1;
    int width = 0;
    for (const char* c = str; *c; ++c) {
        width += glyph(font, *c)[5] * scale;
    }
    if (width > WIDTH - 8 && size > 1) {
        text(center, y + 6, size - 1, color, str);
        return;
    }
    int x = center - width / 2;
    for (; *str; ++str) {
        const uint8_t* p = glyph(font, *str);
        for (int i = 0; i < p[2] * p[3]; ++i) {
            if (p[6 + i / 8] & (0x80 >> (i % 8))) {
                rect(x + ((int8_t)p[4] + i % p[2]) * scale, y + (p[1] + i / p[2]) * scale, scale, scale, color);
            }
        }
        x += p[5] * scale;
    }
}

void begin(const char* title)
{
    if (!pixels) {
        pixels = malloc(WIDTH * HEIGHT * sizeof(*pixels));
        if (!pixels) {
            abort();
        }
    }
    rect(-LEFT, -TOP, WIDTH, HEIGHT, INK);
    rect(12, 12, 36, 2, MINT);
    rect(192, 12, 36, 2, MINT);
    text(120, 7, 1, MINT, title);
}

void finish(const char* hint)
{
    rect(-LEFT, 112 + TOP, WIDTH, HEIGHT - 112 - 2 * TOP, SLATE);
    text(120, 118 + TOP, 1, MUTED, hint);
    present(pixels);
}
