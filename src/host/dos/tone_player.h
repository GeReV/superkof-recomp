/* tone_player.h: plays a list of tones on the PC's timer chip. It says what to write; the timer's interrupt writes it.
 * Plain C, so that it is tested on any machine, and with 32-bit arithmetic only. */
#ifndef SUPERKOF_HOST_DOS_TONE_PLAYER_H
#define SUPERKOF_HOST_DOS_TONE_PLAYER_H

#include <stdbool.h>
#include <stdint.h>

#include "host/host.h"

/* All zero is silent. */
struct tone_player {
    struct host_tone tones[HOST_MAX_TONES];
    int count; /* 0 when nothing plays */
    bool repeat;
    int tone;
    uint32_t passed; /* clocks of this tone that are over */
    bool begun;      /* this tone was written to the chip */
    uint16_t divisor;
    bool gate;
};

struct tone_output {
    bool changed; /* else there is nothing to write */
    bool restart; /* reset the chip, which starts the wave anew, as the original does at every note */
    bool gate;    /* does the speaker sound? If not, the rest means nothing */
    uint16_t divisor;
};

void tone_player_play(struct tone_player *p, const struct host_tone *tones, int count, bool repeat);
void tone_player_stop(struct tone_player *p);

/* Needs the list a faster interrupt than plain tones do? */
bool tone_player_has_sweep(const struct tone_player *p);

/* So many clocks have passed since the last call; 0 right after tone_player_play. */
struct tone_output tone_player_advance(struct tone_player *p, uint32_t clocks);

#endif
