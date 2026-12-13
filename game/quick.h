/* quick.h: fast movement, an improvement that the original does not have. The player walks, jumps and falls in quarter
 * steps of their own clock, while the updates move everything else.
 *
 * struct object keeps the player's nearest column, because everything else reads that. struct quick has the pixels
 * beside it. */
#ifndef SUPERKOF_GAME_QUICK_H
#define SUPERKOF_GAME_QUICK_H

#include "game/game.h"

/* Is the player moved here instead of by the original's rules? */
bool quick_is_running(const struct game *g);

/* A room begins. */
void quick_reset(struct game *g);

/* The wait for the next update begins: switches fast movement on or off if that was asked for. */
void quick_wait_begins(struct game *g);

/* The follower has just come to the player. */
void quick_restart_path(struct game *g);

/* Takes the quarter steps that are due. Returns true if the player looks different or is in another column. */
bool quick_take_steps(struct game *g);

/* Remembers a movement key until the next quarter step, so that no tap is too short. From a rest, that step is now. */
void quick_key_down(struct game *g, uint8_t scan_code);

/* Is this a key whose release counts at once? */
bool quick_key_up(const struct game *g, uint8_t scan_code);

/* The look-ahead must not guess where the player and the camera go: they stay where "current" has them. */
void quick_hold_player(struct scene *next, const struct scene *current);

/* Puts the player and the camera where they are at this time. */
void quick_place_player(const struct game *g, struct slide *slide, uint32_t time);

#endif
