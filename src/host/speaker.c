#include "host/speaker.h"

#include <string.h>

void speaker_play(struct speaker *s, const struct host_tone *tones, int count, bool repeat)
{
    bool soft = s->soft;

    memset(s, 0, sizeof *s);
    s->soft = soft;
    s->repeat = repeat;
    for (int i = 0; i < count && s->count < HOST_MAX_TONES; i++) {
        if (tones[i].steps > 0 && tones[i].step_clocks > 0) { /* a list without length would repeat for ever */
            s->tones[s->count] = tones[i];
            s->count++;
        }
    }
}

void speaker_stop(struct speaker *s)
{
    s->count = 0;
}

static int divisor_now(const struct speaker *s)
{
    const struct host_tone *tone = &s->tones[s->tone];

    return tone->divisor + tone->step * s->step;
}

/* The chip reads its divisor only here, so a sweep within half a wave is not heard. */
static void start_half(struct speaker *s, bool high, unsigned rate)
{
    int clocks = (divisor_now(s) + (high ? 1 : 0)) / 2;

    s->high = high;
    s->half_left = (int64_t)(clocks > 0 ? clocks : 1) * rate;
}

static void start_step(struct speaker *s, unsigned rate)
{
    s->step_left = (int64_t)s->tones[s->tone].step_clocks * rate;
}

/* To the next divisor of a sweep, or the next tone. */
static void end_step(struct speaker *s, unsigned rate)
{
    s->step++;
    if (s->step < s->tones[s->tone].steps) {
        start_step(s, rate);
        return;
    }
    s->step = 0;
    s->started = false;
    s->tone++;
    if (s->tone == s->count) {
        s->tone = 0;
        if (!s->repeat) {
            s->count = 0;
        }
    }
}

/* Goes on by at most this much time. Returns how much; *side is 1, -1 or 0 for silence. */
static int64_t advance(struct speaker *s, int64_t time, unsigned rate, int *side)
{
    if (!s->started) {
        s->started = true;
        start_step(s, rate);
        start_half(s, true, rate);
    }
    bool silent = divisor_now(s) <= 0;
    int64_t part = time < s->step_left ? time : s->step_left;
    if (!silent && s->half_left < part) {
        part = s->half_left;
    }
    *side = silent ? 0 : s->high ? 1 : -1;
    s->step_left -= part;
    if (!silent) {
        s->half_left -= part;
    }
    if (s->step_left == 0) {
        end_step(s, rate);
    }
    if (s->started && s->half_left == 0) {
        start_half(s, !s->high, rate);
    }
    return part;
}

static int volume_now(const struct speaker *s, unsigned rate)
{
    if (!s->soft || s->count == 0 || s->tones[s->tone].steps > 1) {
        return SPEAKER_VOLUME;
    }
    int64_t length = (int64_t)s->tones[s->tone].step_clocks * rate;
    int64_t left = s->started ? s->step_left : length;
    int64_t to_edge = length - left < left ? length - left : left;
    int64_t fade = (int64_t)HOST_SOUND_CLOCKS * rate / 1000 * SPEAKER_FADE_MS;
    return to_edge < fade ? (int)(to_edge * SPEAKER_VOLUME / fade) : SPEAKER_VOLUME;
}

void speaker_render(struct speaker *s, int16_t *samples, int count, unsigned rate)
{
    for (int i = 0; i < count; i++) {
        int64_t left = HOST_SOUND_CLOCKS; /* the time of one sample */
        int64_t sum = 0;
        int volume = volume_now(s, rate);
        while (left > 0 && s->count > 0) {
            int side;
            int64_t part = advance(s, left, rate, &side);
            sum += side * part;
            left -= part;
        }
        samples[i] = (int16_t)(sum * volume / HOST_SOUND_CLOCKS); /* the average keeps it from whistling */
    }
}

void speaker_set_soft(struct speaker *s, bool soft)
{
    s->soft = soft;
}
