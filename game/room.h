/* room.h: play in one room, from entering to leaving it. */
#ifndef SUPERKOF_GAME_ROOM_H
#define SUPERKOF_GAME_ROOM_H

#include "game/game.h"

/* Returns when the player leaves: g->level and the entry fields say where to. */
void game_play_room(struct game *g);

#endif
