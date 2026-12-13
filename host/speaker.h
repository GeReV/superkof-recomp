/* speaker.h: the PC's speaker in software, for hosts that have none. */
#ifndef SUPERKOF_HOST_SPEAKER_H
#define SUPERKOF_HOST_SPEAKER_H

#include "host/host.h"

enum { SPEAKER_VOLUME = 4000 /* of 32767; a square wave is loud */, SPEAKER_FADE_MS = 4 };

/* Zeroed, it is silent. Times are in units of 1 / (clocks a second * samples a second), which are exact for both. */
struct speaker {
    struct host_tone tones[HOST_MAX_TONES];
    int count;
    bool repeat;
    bool started; /* the current tone has */
    int tone;
    int step;
    int64_t step_left;
    int64_t half_left; /* of the wave's current half */
    bool high;
    bool soft;
};

/* Plays the tones, at most HOST_MAX_TONES, at once and in place of what was playing. Copies them. */
void speaker_play(struct speaker *s, const struct host_tone *tones, int count, bool repeat);
void speaker_stop(struct speaker *s);

/* Soft: plain tones fade in and out instead of clicking. Sweeps stay as they are. Holds until it is changed. */
void speaker_set_soft(struct speaker *s, bool soft);

/* Writes the next samples; 0 where nothing plays. The rate, in samples a second, must stay the same during a sound. */
void speaker_render(struct speaker *s, int16_t *samples, int count, unsigned rate);

#endif
