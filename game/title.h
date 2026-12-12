/* title.h: the scenes that play over the title picture. */
#ifndef SUPERKOF_GAME_TITLE_H
#define SUPERKOF_GAME_TITLE_H

#include "game/game.h"

/* Plays the scenes until a key is pressed, and puts the key into g->last_key. */
void attract_run_title_loop(struct game *g);

#endif
