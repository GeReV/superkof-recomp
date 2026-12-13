/* fixtures.h: one update of the things that belong to a level and cannot be killed. From game_PlayRoom. */
#ifndef SUPERKOF_GAME_FIXTURES_H
#define SUPERKOF_GAME_FIXTURES_H

#include "game/game.h"

void update_patroller(struct game *g, int index);
void update_bouncing_blob(struct game *g, int index);
void update_growing_fixture(struct game *g, int index);
void update_ping_pong_fixture(struct game *g, int index);

#endif
