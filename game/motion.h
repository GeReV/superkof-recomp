/* motion.h: smooth motion while a room waits for its next update.
 *
 * The next update is worked out ahead of time with the keys as they are, and everything slides from where it is on the
 * screen to where that update will put it. So a key shows at once, and not only after the next update. */
#ifndef SUPERKOF_GAME_MOTION_H
#define SUPERKOF_GAME_MOTION_H

#include "game/game.h"

enum { UPDATE_MS = 110 /* two ticks */ };

/* Is smooth motion switched on, and not overruled by the original mode? */
bool motion_is_smooth(const struct game *g);

/* How many pictures a second smooth motion draws from now on. */
void motion_set_frame_rate(struct game *g, unsigned fps);

/* Names the mode and the improvements in the window's title. */
void motion_show_mode(const struct game *g);

/* The last update is drawn and shown, and the wait for the next one begins. */
void motion_update_done(struct game *g);

/* A key went up or down during the wait, or was repeated. */
void motion_keys_changed(struct game *g);

/* One round of waiting: shows the picture of this moment if one is due, or the last one again where that keeps the
 * display's pace. Then sleeps for a few milliseconds. */
void motion_round(struct game *g);

/* Something else was shown: the next slide starts from the shown page. */
void motion_stop(struct game *g);

#endif
