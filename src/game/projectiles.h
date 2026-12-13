/* projectiles.h: the player's shots. */
#ifndef SUPERKOF_GAME_PROJECTILES_H
#define SUPERKOF_GAME_PROJECTILES_H

#include "game/game.h"

/* Draws each shot, then lets it hit or fly on. */
void obj_update_projectiles(struct game *g);

#endif
