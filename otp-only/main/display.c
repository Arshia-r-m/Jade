#include "display.h"
#include "pin.h"
#include <stdlib.h>

extern const unsigned char tft_DefaultFont[], tft_Dejavu24[], tft_Ubuntu16[], jade_symbols_16x16[];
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

static void draw_text(int center, int y, int scale, uint16_t color, const char* str, const uint8_t* font)
{
    int width = 0;
    for (const char* c = str; *c; ++c) {
        width += glyph(font, *c)[5] * scale;
    }
    if (width > WIDTH - 8 && font == tft_Dejavu24) {
        text(center, y + 6, scale, color, str);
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

void text(int center, int y, int size, uint16_t color, const char* str)
{
    draw_text(center, y, size == 3 ? 2 : 1, color, str, size == 1 ? tft_DefaultFont : tft_Dejavu24);
}

static void clear(uint16_t color)
{
    if (!pixels) {
        pixels = malloc(WIDTH * HEIGHT * sizeof(*pixels));
        if (!pixels) {
            abort();
        }
    }
    rect(-LEFT, -TOP, WIDTH, HEIGHT, color);
}

static void pin_arrow(int center, int y, char symbol)
{
    const uint8_t* bits = jade_symbols_16x16 + 4 + (symbol - jade_symbols_16x16[2]) * 32;
    for (int i = 0; i < 256; ++i) {
        if (bits[i / 8] & (0x80 >> (i % 8))) {
            rect(center - 8 + i % 16, y + i / 16, 1, 1, 0xffff);
        }
    }
}

void draw_pin(const digit_entry_t* entry)
{
    // Same title, margins, 25/50/25 split and colors as Jade's digit_entry.c.
    const int header = HEIGHT / 5;
    const int body = HEIGHT - header;
    const int pad = HEIGHT > 160 ? 12 : 4;
    const int y = header + body / 10 + pad - TOP;
    const int h = body * 3 / 4 - 2 * pad - 8;
    const int w = DIGIT_ENTRY_CELL_WIDTH;
    const uint16_t green = 0x044c;
    clear(0);
    draw_text(120, (header - 16) / 2 - TOP, 1, 0xffff, entry->title, tft_Ubuntu16);
    for (int i = 0; i < DIGIT_ENTRY_SIZE; ++i) {
        const int x = 120 - DIGIT_ENTRY_SIZE * w / 2 + i * w;
        const int center = x + w / 2;
        rect(x, y, w, h, entry->digit_status[i] == EMPTY ? 0xc618 : green);
        if (entry->digit_status[i] == SELECTED) {
            pin_arrow(center, y + h / 8 - 8, 'K');
            pin_arrow(center, y + 7 * h / 8 - 8, 'L');
        } else {
            rect(x + 2, y + 2, w - 4, h - 4, 0);
        }
        const char cell[] = { entry->cells[i], 0 };
        text(center, y + h / 2 - 9, 2, 0xffff, cell);
    }
    present(pixels);
}

void begin(const char* title)
{
    clear(INK);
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
