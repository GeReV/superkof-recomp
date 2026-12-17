/* tunes.h: the tunes and effects as lists of tones for the host. */
#ifndef SUPERKOF_GAME_TUNES_H
#define SUPERKOF_GAME_TUNES_H

#include "game/types.h"
#include "host/host.h"

typedef enum tune {
    TUNE_TITLE,
    TUNE_HIGH_SCORE,
    TUNE_VICTORY,
    TUNE_COUNT
} tune_t;

typedef struct tune_note {
    uint8_t ticks; /* of the 18.2 Hz clock */
    uint16_t divisor; /* 0: a rest */
} tune_note_t;

enum {
    TICK_CLOCKS = 65536,
    EFFECT_MAX_TONES = 3,
    /* How long a sweep holds each divisor. The original's loop ran as fast as the computer could, so this stands for
     * the computer's speed: 119 an XT, 35 a 6 MHz AT, 19 and 10 a 286 at 8 and 12 MHz, 4 a 486. */
    SWEEP_STEP_CLOCKS = 35 /* the owner's choice, by ear */
};

int tune_note_count(tune_t tune);
const tune_note_t *tune_notes(tune_t tune);

/* Both return the number of tones. */
int tune_tones(tune_t tune, host_tone_t tones[HOST_MAX_TONES]);
int effect_tones(sound_effect_t effect, unsigned step_clocks, host_tone_t tones[EFFECT_MAX_TONES]);

/* Rounded up. */
uint32_t tones_length_ms(const host_tone_t *tones, int count);

#endif
