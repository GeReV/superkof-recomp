#include "game/notice.h"

#include <stdio.h>
#include <string.h>

#include "host/host.h"

enum {
    GLYPH_W = 5,
    GLYPH_H = 7,
    SCALE = 2,
    LETTER_W = (GLYPH_W + 1) * SCALE,
    SPACE_W = 3 * SCALE,
    TOP = 24,
    COLOR_EDGE = 0,
    COLOR_LETTER = 15
};

/* The game's own font has only Hebrew letters and digits. Each row is 5 bits, the left one highest. */
typedef struct glyph {
    char letter;
    uint8_t rows[GLYPH_H];
} glyph_t;

static const glyph_t glyphs[] = {
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}}, {'D', {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}}, {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
    {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0E}}, {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}}, {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}}, {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}}, {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}}, {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
    {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}}, {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}}, {'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
    {'6', {0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
};

void notice_show(game_t *g, const char *text)
{
    snprintf(g->notice.text, sizeof g->notice.text, "%s", text);
    g->notice.start_ms = host_time_ms();
}

static bool is_shown(const game_t *g)
{
    return g->notice.text[0] != '\0' && host_time_ms() - g->notice.start_ms < NOTICE_MS;
}

static void fill(uint8_t *pixels, int x, int y, int size, uint8_t color)
{
    for (int row = y; row < y + size; row++) {
        for (int col = x; col < x + size; col++) {
            if (col >= 0 && col < SCREEN_W) {
                pixels[row * SCREEN_W + col] = color;
            }
        }
    }
}

static void draw_glyph(uint8_t *pixels, const glyph_t *glyph, int x, bool edge)
{
    for (int row = 0; row < GLYPH_H; row++) {
        for (int col = 0; col < GLYPH_W; col++) {
            if ((glyph->rows[row] >> (GLYPH_W - 1 - col) & 1) == 0) {
                continue;
            }
            int left = x + col * SCALE;
            int top = TOP + row * SCALE;
            if (edge) {
                fill(pixels, left - 1, top - 1, SCALE + 2, COLOR_EDGE);
            } else {
                fill(pixels, left, top, SCALE, COLOR_LETTER);
            }
        }
    }
}

static void draw_text(uint8_t *pixels, const char *text, int x, bool edge)
{
    for (; *text != '\0'; text++) {
        if (*text == ' ') {
            x += SPACE_W;
            continue;
        }
        for (size_t i = 0; i < sizeof glyphs / sizeof glyphs[0]; i++) {
            if (glyphs[i].letter == *text) {
                draw_glyph(pixels, &glyphs[i], x, edge);
            }
        }
        x += LETTER_W;
    }
}

void notice_draw(const game_t *g, uint8_t *pixels)
{
    int width = -SCALE; /* no gap after the last letter */

    if (!is_shown(g)) {
        return;
    }
    for (const char *c = g->notice.text; *c != '\0'; c++) {
        width += *c == ' ' ? SPACE_W : LETTER_W;
    }
    int x = PLAYFIELD_X + (PLAYFIELD_W - width) / 2;
    draw_text(pixels, g->notice.text, x, true);
    draw_text(pixels, g->notice.text, x, false);
}

void notice_present(const game_t *g, const uint8_t *pixels)
{
    static uint8_t picture[SCREEN_W * SCREEN_H];

    if (!is_shown(g)) {
        host_present(pixels, g->assets->palette.rgb);
        return;
    }
    memcpy(picture, pixels, sizeof picture);
    notice_draw(g, picture);
    host_present(picture, g->assets->palette.rgb);
}
