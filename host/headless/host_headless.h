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
int headless_shutdown_count(void);

#endif
