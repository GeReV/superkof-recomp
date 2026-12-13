/* wait.h: the only place where the game waits, reads the clock or takes events from the host.
 *
 * While a room or the title waits for its next update with smooth motion on, it shows everything on its way there; see
 * motion.h.
 * Every wait shows the screen when it starts and again now and then, handles the keyboard, and ends the program when
 * the window is closed. */
#ifndef SUPERKOF_GAME_WAIT_H
#define SUPERKOF_GAME_WAIT_H

#include "game/game.h"

/* Durations the original took from the speed of the computer, or gave to Delay. */
enum { SCROLL_IN_STEP_MS = 15, DOOR_STEP_MS = 200 };

/* Keyboard repeat, as a PC/AT does it. */
enum { REPEAT_DELAY_MS = 500, REPEAT_INTERVAL_MS = 91 };

/* Waits until two ticks of the 18.2 Hz clock have passed since the last update. True means: leave the room. */
bool wait_update(struct game *g, enum game_place place);

void wait_ms(struct game *g, unsigned ms);

/* Returns the oldest key not yet read, waiting for one if there is none. */
uint8_t wait_key(struct game *g);

#endif
