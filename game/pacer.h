/* pacer.h: when smooth motion draws a new picture.
 *
 * Where host_present waits for the display, the display is the clock: a picture is presented at every refresh, and a
 * new one is drawn at as many of them as the frame rate asks for. At 30 on a 60 Hz display every picture then stays up
 * for exactly two refreshes; a timer would drift against the display. Elsewhere a timer has to do. */
#ifndef SUPERKOF_GAME_PACER_H
#define SUPERKOF_GAME_PACER_H

#include <stdbool.h>
#include <stdint.h>

struct pacer {
    unsigned fps;
    unsigned refresh; /* of the display, if it sets the pace; 0: the timer does */

    unsigned credit; /* display: a picture is due when this reaches the refresh rate */
    unsigned rounds;
    uint32_t rounds_since_ms;

    uint32_t start_ms; /* timer: picture number n is due n / fps seconds after this */
    unsigned pictures;
};

void pacer_start(struct pacer *p, unsigned fps, unsigned refresh, uint32_t now);

/* Is a new picture due? Call it once before each picture, and with the timer as often as you like. */
bool pacer_is_due(struct pacer *p, uint32_t now);

/* How long to sleep after a round. Short, so that keys are read in time. With the display as the clock the next picture
 * is drawn half a refresh before it appears: late enough for new keys, early enough to be ready. */
unsigned pacer_sleep_ms(const struct pacer *p, uint32_t now);

#endif
