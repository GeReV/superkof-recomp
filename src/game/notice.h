/* notice.h: a short sign over the picture, for what the original has no words for. It is never in the game's pages. */
#ifndef SUPERKOF_GAME_NOTICE_H
#define SUPERKOF_GAME_NOTICE_H

#include "game/game.h"

enum { NOTICE_MS = 1500 };

/* Shows a text for NOTICE_MS instead of an older one. It may have the letters in notice.c, some digits and spaces. */
void notice_show(struct game *g, const char *text);

/* Draws the sign into a picture of SCREEN_W x SCREEN_H colour numbers, if its time is not over. */
void notice_draw(const struct game *g, uint8_t *pixels);

/* Shows a picture on the host, with the sign. */
void notice_present(const struct game *g, const uint8_t *pixels);

#endif
