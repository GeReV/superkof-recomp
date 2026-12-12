/* spawn.h: the enemies that turn up at random. */
#ifndef SUPERKOF_GAME_SPAWN_H
#define SUPERKOF_GAME_SPAWN_H

#include "game/game.h"

/* Once an update: with the level's chance, an enemy appears outside the window's left or right edge. */
void obj_try_spawn_random_enemy(struct game *g);

#endif
