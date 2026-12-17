/* pacer.h: when smooth motion draws a new picture.
 *
 * Where host_present waits for the display, something is presented at every refresh, and a new picture is drawn at the
 * first refresh after it is due. If the frame rate divides the display's, each picture is timed from the one
 * before: at 30 on a 60 Hz display every picture stays up for exactly two refreshes, however the clocks drift. */
#ifndef SUPERKOF_GAME_PACER_H
#define SUPERKOF_GAME_PACER_H

#include <stdbool.h>
#include <stdint.h>

typedef struct pacer {
    unsigned fps;
    unsigned refresh; /* of the display, if host_present waits for it; else 0 */

    uint32_t start_ms; /* picture number n is due n / fps seconds after this */
    unsigned pictures;

    uint32_t round_ms;     /* when the last round began */
    unsigned hurry_rounds; /* refreshes were missed: start drawing early for so many rounds */
} pacer_t;

void pacer_start(pacer_t *p, unsigned fps, unsigned refresh, uint32_t now);

/* Is a new picture due? Call it once at the beginning of each round of waiting. */
bool pacer_is_due(pacer_t *p, uint32_t now);

/* How long to sleep at the end of a round. Short, so that keys are read in time. With a display, until half a refresh
 * before the next one: late enough for new keys, early enough to be ready. */
unsigned pacer_sleep_ms(const pacer_t *p, uint32_t now);

#endif
