/* room.h: play in one room, from entering to leaving it. */
#ifndef SUPERKOF_GAME_ROOM_H
#define SUPERKOF_GAME_ROOM_H

#include "game/game.h"

/* The part of an update that moves and draws everything, without showing it. Returns true if the room ends. */
bool game_draw_update(struct game *g);

/* Returns when the player leaves: g->level and the entry fields say where to. */
void game_play_room(struct game *g);

/* Has the player walked out of the room? The next update then ends it. */
bool game_is_room_left(const struct game *g);

#endif
