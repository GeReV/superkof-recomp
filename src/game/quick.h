/* quick.h: fast movement, an improvement that the original does not have. The player walks, jumps and falls in quarter
 * steps of their own clock, while the updates move everything else.
 *
 * object_t keeps the player's nearest column, because everything else reads that. quick_t has the pixels
 * beside it. */
#ifndef SUPERKOF_GAME_QUICK_H
#define SUPERKOF_GAME_QUICK_H

#include "game/game.h"

/* Is the player moved here instead of by the original's rules? */
bool quick_is_running(const game_t *g);

/* A room begins. */
void quick_reset(game_t *g);

/* The wait for the next update begins: switches fast movement on or off if that was asked for. */
void quick_wait_begins(game_t *g);

/* The follower has just come to the player. */
void quick_restart_path(game_t *g);

/* Takes the quarter steps that are due. Returns true if the player looks different or is in another column. */
bool quick_take_steps(game_t *g);

/* Remembers a movement key until the next quarter step, so that no tap is too short. From a rest, that step is now. */
void quick_key_down(game_t *g, uint8_t scan_code);

/* Is this a key whose release counts at once? */
bool quick_key_up(const game_t *g, uint8_t scan_code);

/* The look-ahead must not guess where the player and the camera go: they stay where "current" has them. */
void quick_hold_player(scene_t *next, const scene_t *current);

/* Puts the player and the camera where they are at this time. */
void quick_place_player(const game_t *g, slide_t *slide, uint32_t time);

#endif
