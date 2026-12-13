/* The PC's speaker in software, sample by sample. */
#include "host/speaker.h"

#include <stdlib.h>

#include "tests/c/check.h"

enum { RATE = 48000, TICK = 65536, MAX_SAMPLES = 600000 };

static struct speaker speaker;
static int16_t samples[MAX_SAMPLES];

static void render(const struct host_tone *tones, int count, bool repeat, int sample_count)
{
    memset(&speaker, 0, sizeof speaker);
    speaker_play(&speaker, tones, count, repeat);
    speaker_render(&speaker, samples, sample_count, RATE);
}

static bool is_near(int value, int expected)
{
    return abs(value - expected) <= 1;
}

/* The first sample from "from" on where the wave changes its side, or is silent. */
static int next_change(int from, int end)
{
    for (int i = from + 1; i < end; i++) {
        if ((samples[i] > 0) != (samples[from] > 0) || (samples[i] == 0) != (samples[from] == 0)) {
            return i;
        }
    }
    return end;
}

static bool is_silent(int from, int to)
{
    for (int i = from; i < to; i++) {
        if (samples[i] != 0) {
            return false;
        }
    }
    return true;
}

static void test_pitch(void)
{
    const struct host_tone tone = {2712, 0, 1, HOST_SOUND_CLOCKS};
    int rises = 1; /* it starts high */

    render(&tone, 1, false, RATE + 100);
    for (int i = 1; i < RATE; i++) {
        rises += samples[i - 1] <= 0 && samples[i] > 0;
    }
    CHECK(is_near(rises, 440));
    CHECK(samples[5] == SPEAKER_VOLUME && samples[60] == -SPEAKER_VOLUME);
    CHECK(samples[RATE - 2] != 0 && is_silent(RATE, RATE + 100));
}

static void test_silence(void)
{
    const struct host_tone rest = {0, 0, 1, TICK};
    const struct host_tone tone = {2000, 0, 1, TICK};

    render(&rest, 1, true, 10000);
    CHECK(is_silent(0, 10000));
    memset(&speaker, 0, sizeof speaker);
    memset(samples, 1, 1000 * sizeof samples[0]);
    speaker_render(&speaker, samples, 1000, RATE);
    CHECK(is_silent(0, 1000));
    render(&tone, 1, true, 100);
    CHECK(!is_silent(0, 100));
    speaker_stop(&speaker);
    speaker_render(&speaker, samples, 1000, RATE);
    CHECK(is_silent(0, 1000));
}

static void test_length(void)
{
    const struct host_tone tones[] = {{2000, 0, 1, TICK}, {0, 0, 1, TICK}, {4000, 0, 1, TICK}};
    int first = 0;

    render(tones, 3, false, 10000);
    while (first < 10000 && samples[first] != 0) {
        first++;
    }
    CHECK(is_near(first, 2636));
    CHECK(is_near(next_change(first + 1, 10000), 5272));
    CHECK(samples[5274] > 0 && samples[7900] != 0 && is_silent(7911, 10000));
}

/* The chip takes a new divisor only when a half of the wave ends. */
static void test_sweep_waits_for_the_half_wave(void)
{
    const struct host_tone sweep = {9000, 4, 1001, 10};

    render(&sweep, 1, false, 1000);
    int low = next_change(0, 1000);
    int high = next_change(low + 1, 1000);
    CHECK(samples[0] > 0 && is_near(low, 181));
    CHECK(samples[low + 2] < 0 && is_near(high, 398));
    CHECK(samples[high + 1] > 0 && is_near(next_change(high + 1, 1000), 402));
    CHECK(is_silent(404, 1000));
}

static void test_chunks(void)
{
    static int16_t whole[5000];
    const struct host_tone tones[] = {{3001, 7, 50, 999}, {0, 0, 1, 5001}, {777, 0, 1, 30000}};

    render(tones, 3, true, 5000);
    memcpy(whole, samples, sizeof whole);
    static const int sizes[] = {1, 7, 512};
    for (int s = 0; s < 3; s++) {
        render(tones, 3, true, 0);
        for (int at = 0; at < 5000; at += sizes[s]) {
            int count = 5000 - at < sizes[s] ? 5000 - at : sizes[s];
            speaker_render(&speaker, samples + at, count, RATE);
        }
        CHECK(memcmp(whole, samples, sizeof whole) == 0);
    }
}

static void test_repeat(void)
{
    const struct host_tone tones[] = {{0, 0, 1, TICK}, {3000, 0, 1, TICK}};

    render(tones, 2, true, MAX_SAMPLES);
    for (int round = 0; round < 100; round += 33) {
        int start = (int)((2 * (int64_t)round + 1) * TICK * RATE / HOST_SOUND_CLOCKS);
        CHECK(is_silent(start - 100, start - 1));
        CHECK(samples[start + 1] > 0 && samples[start + 1 + 58] > 0 && samples[start + 1 + 63] < 0);
    }
}

static void test_odd_lists(void)
{
    const struct host_tone dying = {10, 100, 100, 10};
    const struct host_tone empty[] = {{1000, 0, 0, TICK}, {1000, 0, 1, 0}};
    const struct host_tone tiny = {1, 0, 1, TICK};

    render(&dying, 1, false, 1000);
    for (int i = 0; i < 1000; i++) {
        CHECK(abs(samples[i]) <= SPEAKER_VOLUME);
    }
    CHECK(is_silent(42, 1000));
    render(empty, 2, true, 1000);
    CHECK(is_silent(0, 1000));
    render(&tiny, 1, true, 1000);
    render(&tiny, 0, true, 1000);
    CHECK(is_silent(0, 1000));
}

static int loudest(int from, int to)
{
    int most = 0;

    for (int i = from; i < to; i++) {
        most = abs(samples[i]) > most ? abs(samples[i]) : most;
    }
    return most;
}

/* Notes fade in and out instead of clicking; sweeps, which are all click, do not. */
static void test_soft_notes(void)
{
    const struct host_tone tones[] = {{3000, 0, 1, TICK}, {3000, 0, 1, TICK}, {9000, 4, 1001, 35}};
    enum { EDGE = 2636, FADE = RATE / 1000 * SPEAKER_FADE_MS };

    memset(&speaker, 0, sizeof speaker);
    speaker_set_soft(&speaker, true);
    speaker_play(&speaker, tones, 3, false);
    speaker_render(&speaker, samples, 8000, RATE);
    CHECK(loudest(0, 5) < SPEAKER_VOLUME / 10 && loudest(EDGE - 5, EDGE + 5) < SPEAKER_VOLUME / 10);
    CHECK(loudest(FADE, EDGE - FADE) == SPEAKER_VOLUME && loudest(EDGE + FADE, 2 * EDGE - FADE) == SPEAKER_VOLUME);
    int half = loudest(EDGE + FADE / 2 - 5, EDGE + FADE / 2 + 5);
    CHECK(half > SPEAKER_VOLUME * 4 / 10 && half < SPEAKER_VOLUME * 6 / 10);
    CHECK(loudest(2 * EDGE + 3, 2 * EDGE + 10) == SPEAKER_VOLUME);

    speaker_set_soft(&speaker, false);
    speaker_play(&speaker, tones, 3, false);
    speaker_render(&speaker, samples, 8000, RATE);
    CHECK(samples[0] == SPEAKER_VOLUME && samples[EDGE + 3] == SPEAKER_VOLUME);
}

int main(void)
{
    test_pitch();
    test_silence();
    test_length();
    test_sweep_waits_for_the_half_wave();
    test_chunks();
    test_repeat();
    test_odd_lists();
    test_soft_notes();
    return check_result();
}
