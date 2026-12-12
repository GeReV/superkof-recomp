/* object.h: spawning, deleting, moving and hitting objects. */
#ifndef SUPERKOF_GAME_OBJECT_H
#define SUPERKOF_GAME_OBJECT_H

#include "game/game.h"

/* Adds an object as the last one. The caller makes sure that a slot is free. */
void obj_spawn(struct game *g, int x, int y, uint8_t frame, uint8_t sprite, enum object_kind kind, uint8_t hp);

/* The same during play, unless SPAWN_LIMIT objects exist already. Returns the new object or NULL. */
struct object *obj_spawn_in_play(struct game *g, int x, int y, uint8_t frame, uint8_t sprite, enum object_kind kind,
                                 uint8_t hp);

/* Starts an object's death, which plays its sprite from first_frame to the last. */
void obj_start_dying(struct object *object, uint8_t first_frame);

/* Where value has to go to reach target: -1, 0 or 1. */
int direction_to(int value, int target);

/* Moves the last object into this one's slot. Never removes the player, even for a slot already deleted. */
void obj_delete(struct game *g, int index);

/* Move by dx or dy, or up to the first of g->blocks in the way, and leave the distance moved in dx or dy. */
void obj_move_x_collide(struct game *g, struct object *object);
void obj_move_y_collide(struct game *g, struct object *object);

/* Whether ground_class is something to walk on. */
bool obj_is_on_ground(const struct object *object);

/* Sets ground_class, and ground_block if the object stands on one of g->blocks. */
void obj_probe_ground(struct game *g, struct object *object);

/* Takes hit points and scores them. A killed object pays for one point more than it had. */
void obj_hit_and_score(struct game *g, int index, uint8_t damage);

#endif
