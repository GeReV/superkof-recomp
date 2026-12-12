/* collision.h: the blocks around an object, and what the player touches. */
#ifndef SUPERKOF_GAME_COLLISION_H
#define SUPERKOF_GAME_COLLISION_H

#include "game/game.h"

/* Makes block n from object n + 1, for every object but the player. */
void coll_build_object_blocks(struct game *g);

/* Adds the solid and deadly tiles around an object. */
void coll_add_map_blocks_around(struct game *g, int index);

/* These return an object's index, or 0 for none. They need coll_build_object_blocks. */
int coll_find_touched_enemy_or_item(const struct game *g);
int coll_find_door_at_player(const struct game *g);

bool coll_player_touches_deadly(const struct game *g);

#endif
