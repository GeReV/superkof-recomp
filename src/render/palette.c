#include "render/palette.h"

#include <string.h>

/* clang-format off */
static const uint8_t ega_colors[EGA_COLOR_COUNT][3] = {
    {0, 0, 0},    {0, 0, 170},    {0, 170, 0},    {0, 170, 170},  {170, 0, 0},    {170, 0, 170},
    {170, 85, 0}, {170, 170, 170}, {85, 85, 85},  {85, 85, 255},  {85, 255, 85},  {85, 255, 255},
    {255, 85, 85}, {255, 85, 255}, {255, 255, 85}, {255, 255, 255},
};
/* clang-format on */

void palette_init(palette_t *palette)
{
    memset(palette, 0, sizeof *palette);
    memcpy(palette->rgb, ega_colors, sizeof ega_colors);
    palette->count = EGA_COLOR_COUNT;
}

int palette_find_or_add(palette_t *palette, uint8_t r, uint8_t g, uint8_t b)
{
    for (int i = 0; i < palette->count; i++) {
        const uint8_t *entry = palette->rgb[i];
        if (entry[0] == r && entry[1] == g && entry[2] == b) {
            return i;
        }
    }

    if (palette->count >= COLOR_TRANSPARENT) {
        return -1;
    }

    uint8_t *entry = palette->rgb[palette->count];
    entry[0] = r;
    entry[1] = g;
    entry[2] = b;
    return palette->count++;
}
