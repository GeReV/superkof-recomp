/* ahead.h: what the next update will draw, worked out on a copy of the game. For smooth motion only. */
#ifndef SUPERKOF_GAME_AHEAD_H
#define SUPERKOF_GAME_AHEAD_H

#include "game/game.h"

/* The scene the room's next update draws if the keys stay as they are. NULL when that update has no scene to slide to:
 * the room ends, a picture opens, or the game would wait or leave. The scene stays valid until the next call. The game
 * itself does not change, and nothing happens outside the copy. */
const struct scene *ahead_scene(const struct game *g);

/* For whatever waits or leaves: on a copy that looks ahead, gives up and does not return. Else does nothing. */
void ahead_leave(const struct game *g);

#endif
