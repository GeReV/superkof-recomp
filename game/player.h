/* player.h: the player, the monkey on the player's shoulder and the one that follows. */
#ifndef SUPERKOF_GAME_PLAYER_H
#define SUPERKOF_GAME_PLAYER_H

#include "game/game.h"

/* One update of the living player. True: the player went through a door and the room ends. */
bool player_update(struct game *g);

/* Draws the player, moved a little while shooting, and the companion. */
void player_draw(struct game *g);

/* p1_DrawCompanion: the monkey on the shoulder. */
void p1_draw_companion(struct game *g);

/* Lets the follower start where the player is. */
void p1_reset_follower_trail(struct game *g);

/* Moves and draws the follower, if there is one. */
void p1_update_follower(struct game *g);

#endif
