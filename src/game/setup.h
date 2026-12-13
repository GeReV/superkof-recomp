/* setup.h: gets the level g->level ready to play. */
#ifndef SUPERKOF_GAME_SETUP_H
#define SUPERKOF_GAME_SETUP_H

#include "game/game.h"

/* Loads the map and places the level's objects after the player, who keeps position and energy. */
void lvl_setup_level(struct game *g);

/* Opens the way out that the level 8 boss blocks. */
void map_patch_level_8_after_boss(struct game *g);

#endif
