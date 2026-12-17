/* player.h: the player, the monkey on the player's shoulder and the one that follows. */
#ifndef SUPERKOF_GAME_PLAYER_H
#define SUPERKOF_GAME_PLAYER_H

#include "game/game.h"

/* One update of the living player. True: the player went through a door and the room ends. */
bool player_update(game_t *g);

/* What fast movement shares with player_update: the speed of a jump, landing on a monster, and the frame for walking,
 * standing or being in the air. change_legs: time for the other leg. A shooting frame stays. */
int8_t player_jump_speed(const game_t *g);
void player_stomp(game_t *g, object_t *player);
void player_choose_frame(game_t *g, object_t *player, bool change_legs);

/* Draws the player, moved a little while shooting, and the companion. */
void player_draw(game_t *g);

/* p1_DrawCompanion: the monkey on the shoulder. */
void p1_draw_companion(game_t *g);

/* The follower's frame for one of the player's. */
uint8_t player_follower_frame(uint8_t player_frame);

/* Lets the follower start where the player is. */
void p1_reset_follower_trail(game_t *g);

/* Moves and draws the follower, if there is one. */
void p1_update_follower(game_t *g);

#endif
