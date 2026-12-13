/* bosses.h: one update of the four bosses and what belongs to them. From game_PlayRoom, EMONKEY 1000:369a. */
#ifndef SUPERKOF_GAME_BOSSES_H
#define SUPERKOF_GAME_BOSSES_H

#include "game/game.h"

void update_boss_l8(struct game *g, int index);
void update_boss_l8_segment(struct game *g, int index);
void update_fuse(struct game *g, int index);
void update_boss_l12(struct game *g, int index);
void update_boss_l12_rider(struct game *g, int index);
void update_boss_l16(struct game *g, int index);
void update_boss_l20(struct game *g, int index);
void update_homing_missile(struct game *g, int index);

#endif
