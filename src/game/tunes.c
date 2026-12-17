#include "game/tunes.h"

#include <assert.h>

/* snd_TuneTitle, EMONKEY 1a0e:0196 */
/* clang-format off */
static const tune_note_t title_notes[] = {
    {3, 2838}, {3, 2838}, {3, 2838}, {3, 2838}, {3, 2529}, {3, 2838}, {3, 3375}, {3, 3375}, {3, 3789}, {3, 4253},
    {3, 3789}, {3, 4253}, {3, 3375}, {3, 4253}, {3, 5057}, {3, 5057}, {3, 4253}, {3, 4253}, {3, 4253}, {3, 3375},
    {3, 2838}, {3, 2529}, {3, 2838}, {3, 3375}, {6, 2838}, {15, 3789}, {3, 0}, {3, 2838}, {3, 2838}, {3, 2838},
    {3, 2838}, {3, 2529}, {3, 2838}, {3, 3375}, {3, 3375}, {3, 3789}, {3, 4253}, {3, 3789}, {3, 4253}, {3, 3375},
    {3, 4253}, {3, 5057}, {3, 5057}, {3, 5677}, {3, 5677}, {3, 4253}, {3, 3375}, {3, 3789}, {3, 3186}, {3, 4506},
    {3, 3789}, {21, 4253}, {3, 0}
};

/* snd_TuneHighScore, EMONKEY 1a0e:026a */
static const tune_note_t high_score_notes[] = {
    {6, 5677}, {2, 5677}, {6, 5677}, {2, 6372}, {6, 6751}, {2, 5677}, {6, 4253}, {2, 3789}, {6, 3375}, {2, 3375},
    {6, 3375}, {2, 3789}, {8, 4253}, {6, 4253}, {2, 4506}, {6, 5057}, {2, 5057}, {6, 5057}, {2, 4506}, {6, 4253},
    {2, 4506}, {6, 4253}, {2, 5057}, {6, 5677}, {2, 5057}, {6, 5677}, {2, 6751}, {8, 5677}, {6, 5677}, {2, 5677},
    {6, 5677}, {2, 5677}, {6, 5677}, {2, 6372}, {6, 6751}, {2, 5677}, {6, 4253}, {2, 3789}, {6, 3375}, {2, 3375},
    {6, 3375}, {2, 3789}, {8, 4253}, {8, 4253}, {8, 3789}, {8, 3789}, {8, 4253}, {8, 4506}, {4, 4253}, {2, 5677},
    {2, 5677}, {2, 5677}, {2, 6751}, {2, 5677}, {16, 4253}
};

/* snd_TuneVictory, EMONKEY 1a0e:0346 */
static const tune_note_t victory_notes[] = {
    {4, 6751}, {4, 5677}, {6, 5677}, {2, 5677}, {4, 6372}, {4, 5057}, {6, 5057}, {2, 5057}, {2, 4506}, {2, 4506},
    {4, 4506}, {4, 5057}, {4, 4506}, {4, 4253}, {4, 3789}, {8, 3375}, {4, 6751}, {4, 5677}, {6, 5677}, {2, 5677},
    {4, 6372}, {4, 5057}, {6, 5057}, {2, 5057}, {2, 4506}, {2, 4506}, {4, 4506}, {4, 5057}, {4, 4506}, {4, 3789},
    {4, 4253}, {8, 4253}, {4, 3375}, {4, 4253}, {4, 5677}, {4, 6751}, {4, 6372}, {4, 3789}, {8, 3789}, {2, 4506},
    {2, 4506}, {4, 4506}, {4, 5057}, {4, 4506}, {4, 4253}, {4, 3789}, {8, 3375}, {4, 3375}, {4, 4253}, {4, 5677},
    {4, 6751}, {4, 6372}, {4, 3789}, {8, 3789}, {2, 4506}, {2, 4506}, {4, 4506}, {4, 5057}, {4, 4506}, {4, 3789},
    {4, 4253}, {8, 4253}
};

static const struct {
    const tune_note_t *notes;
    int count;
} tunes[TUNE_COUNT] = {
    {title_notes, sizeof title_notes / sizeof title_notes[0]},
    {high_score_notes, sizeof high_score_notes / sizeof high_score_notes[0]},
    {victory_notes, sizeof victory_notes / sizeof victory_notes[0]}
};

/* clang-format on */

int tune_note_count(tune_t tune)
{
    return tunes[tune].count;
}

const tune_note_t *tune_notes(tune_t tune)
{
    return tunes[tune].notes;
}

static host_tone_t plain_tone(uint16_t divisor, uint32_t clocks)
{
    host_tone_t tone = {0, 0, 1, 0};

    tone.divisor = divisor;
    tone.step_clocks = clocks;
    return tone;
}

/* As snd_Int1CHandler, EMONKEY 1797:0000, plays them. For a rest it closes the speaker's gate for one tick only, but it
 * has also reset the timer chip, which then stays silent until the next note gives it a divisor. */
int tune_tones(tune_t tune, host_tone_t tones[HOST_MAX_TONES])
{
    assert(tunes[tune].count <= HOST_MAX_TONES);
    for (int i = 0; i < tunes[tune].count; i++) {
        const tune_note_t *note = &tunes[tune].notes[i];
        tones[i] = plain_tone(note->divisor, (uint32_t)note->ticks * TICK_CLOCKS);
    }
    return tunes[tune].count;
}

/* ega_SpeakerSweep, EMONKEY 17ca:0000. It plays the first divisor, and all up to the last one. */
static host_tone_t sweep(int first, int last, int step, unsigned step_clocks)
{
    host_tone_t tone;

    tone.divisor = (uint16_t)first;
    tone.step = (int16_t)step;
    tone.steps = (uint16_t)((last - first) / step + 1);
    tone.step_clocks = step_clocks;
    return tone;
}

/* evt_PlaySoundEffect, EMONKEY 1000:1542 */
int effect_tones(sound_effect_t effect, unsigned step_clocks, host_tone_t tones[EFFECT_MAX_TONES])
{
    enum {
        BEEP_CLOCKS = HOST_SOUND_CLOCKS / 10
    };

    switch (effect) {
    case SOUND_SHOT:
        tones[0] = sweep(3000, 1000, -2, step_clocks);
        return 1;
    case SOUND_LAND:
        tones[0] = sweep(10000, 9000, -1, step_clocks);
        return 1;
    case SOUND_HIT:
        tones[0] = sweep(9000, 13000, 4, step_clocks);
        return 1;
    case SOUND_STOMP:
        tones[0] = sweep(9000, 13000, 2, step_clocks);
        return 1;
    case SOUND_DYING:
        tones[0] = sweep(10, 10000, 100, step_clocks);
        return 1;
    case SOUND_LOCKED:
        tones[0] = sweep(1000, 2000, 20, step_clocks);
        return 1;
    case SOUND_EXTRA_LIFE:
        tones[0] = plain_tone(4000, BEEP_CLOCKS);
        tones[1] = plain_tone(3000, BEEP_CLOCKS);
        tones[2] = plain_tone(2000, BEEP_CLOCKS);
        return 3;
    }
    return 0;
}

uint32_t tones_length_ms(const host_tone_t *tones, int count)
{
    uint64_t clocks = 0;

    for (int i = 0; i < count; i++) {
        clocks += (uint64_t)tones[i].steps * tones[i].step_clocks;
    }
    return (uint32_t)((clocks * 1000 + HOST_SOUND_CLOCKS - 1) / HOST_SOUND_CLOCKS);
}
