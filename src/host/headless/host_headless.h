/* host_headless.h: a host without screen or keyboard, for tests. Time passes only when the game sleeps. */
#ifndef SUPERKOF_HOST_HEADLESS_H
#define SUPERKOF_HOST_HEADLESS_H

#include "host/host.h"

/* Queues an event that arrives after delay_ms. Events must be queued in the order they arrive. */
void headless_push(enum host_event_type type, uint8_t scan_code, uint32_t delay_ms);

void headless_advance(uint32_t ms);

/* The program ends with exit code 4 when this much time passes: a game that waits for ever must not hang a test.
 * One hour unless set. */
void headless_set_time_limit(uint32_t ms);

int headless_present_count(void);

/* The last picture shown, 320x200 colour numbers; NULL before the first. */
const uint8_t *headless_last_pixels(void);

/* Called after each picture; NULL for nothing. */
void headless_on_present(void (*callback)(void));

/* How long showing a picture takes, as on a slow computer. 0 unless set. */
void headless_set_present_time(uint32_t ms);

/* A display: showing a picture waits for the next refresh. 0, as it is at first: no waiting. Set it before the game
 * asks for its frame rate. */
void headless_set_refresh_rate(unsigned rate);

/* Called for each sound the game starts, and with NULL, 0, false when it stops them; NULL for nothing. */
void headless_on_sound(void (*callback)(const struct host_tone *tones, int count, bool repeat));

/* What the game last told host_soften_sound. */
bool headless_sound_is_soft(void);

int headless_shutdown_count(void);

#endif
