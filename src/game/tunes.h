/* tunes.h: the tunes and effects as lists of tones for the host. */
#ifndef SUPERKOF_GAME_TUNES_H
#define SUPERKOF_GAME_TUNES_H

#include "game/types.h"
#include "host/host.h"

enum tune { TUNE_TITLE, TUNE_HIGH_SCORE, TUNE_VICTORY, TUNE_COUNT };

struct tune_note {
    uint8_t ticks; /* of the 18.2 Hz clock */
    uint16_t divisor; /* 0: a rest */
};

enum {
    TICK_CLOCKS = 65536,
    EFFECT_MAX_TONES = 3,
    /* How long a sweep holds each divisor. The original's loop ran as fast as the computer could, so this stands for
     * the computer's speed: 119 an XT, 35 a 6 MHz AT, 19 and 10 a 286 at 8 and 12 MHz, 4 a 486. */
    SWEEP_STEP_CLOCKS = 35 /* the owner's choice, by ear */
};

int tune_note_count(enum tune tune);
const struct tune_note *tune_notes(enum tune tune);

/* Both return the number of tones. */
int tune_tones(enum tune tune, struct host_tone tones[HOST_MAX_TONES]);
int effect_tones(enum sound_effect effect, unsigned step_clocks, struct host_tone tones[EFFECT_MAX_TONES]);

/* Rounded up. */
uint32_t tones_length_ms(const struct host_tone *tones, int count);

#endif
