/* palette.h: the one 256-colour palette, collected from the colours the images use. */
#ifndef SUPERKOF_RENDER_PALETTE_H
#define SUPERKOF_RENDER_PALETTE_H

#include <stdint.h>

enum {
    PALETTE_SIZE = 256,
    EGA_COLOR_COUNT = 16,
    COLOR_TRANSPARENT = 255 /* reserved: never a real colour */
};

typedef struct palette {
    uint8_t rgb[PALETTE_SIZE][3];
    int count;
} palette_t;

/* Starts with the 16 EGA colours, because the game also draws by colour number. */
void palette_init(palette_t *palette);

/* Returns the colour's index, adding it if new, or -1 when 255 colours are already used. */
int palette_find_or_add(palette_t *palette, uint8_t r, uint8_t g, uint8_t b);

#endif
