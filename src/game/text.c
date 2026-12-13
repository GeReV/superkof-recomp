#include "game/text.h"

#include "game/level_data.h"

enum { FIRST_LETTER = 0x80, LAST_LETTER = 0x9A, FIRST_LETTER_TILE = 2, SPACE_TILE = 0 };

static const struct image_view *glyph(const struct game *g, int font_set, uint8_t c)
{
    const struct tile_set *lobby = &g->assets->tile_sets[level_tile_set[0]];

    if (c >= '0' && c <= '9') {
        return &g->assets->digits[c - '0'].view;
    }
    if (c >= FIRST_LETTER && c <= LAST_LETTER) {
        return &lobby->tiles[font_set * FONT_SET_GLYPHS + c - FIRST_LETTER + FIRST_LETTER_TILE].frames[0];
    }
    return &lobby->tiles[SPACE_TILE].frames[0];
}

/* vid_DrawText16, EMONKEY 1000:32a8 */
void text_draw(struct game *g, int col, int row, int font_set, const char *text)
{
    for (int i = 0; text[i] != '\0'; i++) {
        render_image(&g->renderer, (col + i) * 2 + PLAYFIELD_X / COLUMN_W, row * TILE_SIZE + PLAYFIELD_Y,
                     glyph(g, font_set, (uint8_t)text[i]), DRAW_OPAQUE);
    }
}
