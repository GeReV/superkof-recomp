/* text.h: 16x16 text in the playfield. */
#ifndef SUPERKOF_GAME_TEXT_H
#define SUPERKOF_GAME_TEXT_H

#include "game/game.h"

/* Hebrew letters are the lobby's tiles, in three colours: font sets 0 to 2. */
enum {
    FONT_TITLE = 0,
    FONT_PLAIN = 1,
    FONT_HIGHLIGHT = 2,
    FONT_SET_GLYPHS = 28
};

/* text is in code page 862 and visual order: digits, the letters 0x80 to 0x9A, and anything else is a space.
 * col and row count 16-pixel places from the playfield's top left. */
void text_draw(game_t *g, int col, int row, int font_set, const char *text);

#endif
