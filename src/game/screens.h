/* screens.h: everything that fills the playfield other than play: pictures, the score table and name entry. */
#ifndef SUPERKOF_GAME_SCREENS_H
#define SUPERKOF_GAME_SCREENS_H

#include "game/game.h"

/* Slides page 1's playfield over page 0's. */
void scr_scroll_in(struct game *g);

/* Shows a picture until a key is pressed. show_trail marks the way to the current level on the map. */
void scr_show_picture_wait_key(struct game *g, enum picture_id picture, bool show_trail);

void scr_show_help(struct game *g);

/* Ends the game: the next level is the lobby. */
void scr_show_victory(struct game *g);

/* Shows the score table until a key is pressed, with one place (from 1) in another colour. */
void hs_show_table(struct game *g, int highlight);

/* Puts g->score at a place from 1 to 8, asks for the name, saves the table and shows it. */
void hs_enter_name(struct game *g, int rank);

#endif
