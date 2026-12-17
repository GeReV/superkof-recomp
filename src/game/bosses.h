/* bosses.h: one update of the four bosses and what belongs to them. From game_PlayRoom, EMONKEY 1000:369a. */
#ifndef SUPERKOF_GAME_BOSSES_H
#define SUPERKOF_GAME_BOSSES_H

#include "game/game.h"

void update_boss_l8(game_t *g, int index);
void update_boss_l8_segment(game_t *g, int index);
void update_fuse(game_t *g, int index);
void update_boss_l12(game_t *g, int index);
void update_boss_l12_rider(game_t *g, int index);
void update_boss_l16(game_t *g, int index);
void update_boss_l20(game_t *g, int index);
void update_homing_missile(game_t *g, int index);

#endif
