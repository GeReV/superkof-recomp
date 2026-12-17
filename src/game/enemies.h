/* enemies.h: one update of each common enemy. From game_PlayRoom, EMONKEY 1000:369a.
 *
 * Each function may spawn objects or delete its own; a deleted object's slot then holds the last object. */
#ifndef SUPERKOF_GAME_ENEMIES_H
#define SUPERKOF_GAME_ENEMIES_H

#include "game/game.h"

void update_chase_hopper(game_t *g, int index);
void update_slow_walker(game_t *g, int index);
void update_fast_walker(game_t *g, int index);
void update_bouncing_ball(game_t *g, int index);
void update_hopper(game_t *g, int index);
void update_bomber(game_t *g, int index);
void update_bomb(game_t *g, int index);
void update_homing_flyer(game_t *g, int index);
void update_bouncing_flyer(game_t *g, int index);
void update_ceiling_dropper(game_t *g, int index);

#endif
