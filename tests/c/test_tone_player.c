#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "game/tunes.h"
#include "host/dos/tone_player.h"

enum { TICK = 65536, SLOW = 1193 /* 1000 times a second */, FAST = 298 /* 4000 */, MAX_HALVES = 400 };

static struct tone_player player;

static void play(const struct host_tone *tones, int count, bool repeat)
{
    memset(&player, 0, sizeof player);
    tone_player_play(&player, tones, count, repeat);
}

static bool is(struct tone_output o, bool restart, uint16_t divisor)
{
    return o.changed && o.gate && o.restart == restart && o.divisor == divisor;
}

static bool is_silence(struct tone_output o)
{
    return o.changed && !o.gate;
}

/* Advances until something changes. Returns the clocks that took, or 0 after "limit". */
static uint32_t until_change(uint32_t clocks, uint32_t limit, struct tone_output *o)
{
    memset(o, 0, sizeof *o);
    for (uint32_t passed = clocks; passed <= limit; passed += clocks) {
        *o = tone_player_advance(&player, clocks);
        if (o->changed) {
            return passed;
        }
    }
    return 0;
}

static void test_plain_tones(void)
{
    const struct host_tone tones[] = {{3000, 0, 1, TICK}, {3000, 0, 1, TICK}, {0, 0, 1, 2 * TICK}, {4000, 0, 1, TICK}};
    struct tone_output o;

    play(tones, 4, false);
    CHECK(!tone_player_has_sweep(&player));
    CHECK(is(tone_player_advance(&player, 0), true, 3000));
    CHECK(until_change(SLOW, 9 * TICK, &o) == 55 * SLOW && is(o, true, 3000)); /* the same note again, heard as two */
    CHECK(until_change(SLOW, 9 * TICK, &o) == 55 * SLOW && is_silence(o));     /* 2 * TICK is just under 110 * SLOW */
    CHECK(until_change(SLOW, 9 * TICK, &o) == 110 * SLOW && is(o, true, 4000));
    CHECK(until_change(SLOW, 9 * TICK, &o) == 55 * SLOW && is_silence(o));
    CHECK(until_change(SLOW, 9 * TICK, &o) == 0);
}

static void test_repeating_does_not_drift(void)
{
    static struct host_tone tones[HOST_MAX_TONES];
    int count = tune_tones(TUNE_TITLE, tones);
    uint32_t length = 0, passed = 0;
    struct tone_output o;

    for (int i = 0; i < count; i++) {
        length += tones[i].step_clocks;
    }
    play(tones, count, true);
    tone_player_advance(&player, 0);
    for (int round = 1; round <= 100; round++) {
        for (int i = 0; i < count; i++) {
            passed += until_change(SLOW, 99 * TICK, &o);
        }
        CHECK(is(o, true, tones[0].divisor));
        CHECK(passed - round * length < SLOW);
    }
}

static void test_sweep(void)
{
    const struct host_tone tones[] = {{9000, 4, 1001, 35}};
    uint32_t passed = 0;

    play(tones, 1, false);
    CHECK(tone_player_has_sweep(&player));
    CHECK(is(tone_player_advance(&player, 0), true, 9000));
    while (passed < TICK) {
        struct tone_output o = tone_player_advance(&player, FAST);
        passed += FAST;
        if (passed >= 1001 * 35) {
            CHECK(is_silence(o));
            break;
        }
        CHECK(is(o, false, (uint16_t)(9000 + passed / 35 * 4)));
    }
}

static void test_odd_lists(void)
{
    const struct host_tone note = {3000, 0, 1, TICK}, other = {5000, 0, 1, TICK}, nothing = {3000, 0, 0, TICK},
                           moment = {3000, 0, 1, 0};
    const struct host_tone empty[] = {nothing, moment}, mixed[] = {nothing, other, moment};
    struct tone_output o;

    play(&note, 1, true);
    tone_player_advance(&player, 0);
    tone_player_advance(&player, 1000);
    tone_player_play(&player, &other, 1, false); /* in place of the other */
    CHECK(is(tone_player_advance(&player, 0), true, 5000));
    CHECK(until_change(SLOW, 9 * TICK, &o) == 55 * SLOW && is_silence(o));

    play(&note, 1, true);
    tone_player_advance(&player, 0);
    tone_player_stop(&player);
    CHECK(is_silence(tone_player_advance(&player, 0)));
    CHECK(until_change(SLOW, 9 * TICK, &o) == 0);

    play(empty, 2, true); /* no length at all: must not go round for ever */
    CHECK(until_change(SLOW, 9 * TICK, &o) == 0);
    play(&note, 0, true);
    CHECK(until_change(SLOW, 9 * TICK, &o) == 0);
    play(mixed, 3, true);
    CHECK(is(tone_player_advance(&player, 0), true, 5000));
    CHECK(until_change(SLOW, 9 * TICK, &o) == 55 * SLOW && is(o, true, 5000));
}

/* The chip: a new divisor counts from the end of the running half wave. Returns the length of the sound in clocks, and
 * the half waves. */
static uint32_t listen(const struct host_tone *tones, int count, uint32_t every, uint32_t halves[MAX_HALVES],
                       int *half_count)
{
    uint32_t now = 0, half_began = 0, half = 0, divisor = 0;

    play(tones, count, false);
    *half_count = 0;
    while (now < 99 * TICK) {
        struct tone_output o = tone_player_advance(&player, now == 0 ? 0 : every);
        while (half > 0 && half_began + half <= now) { /* with the divisor from before this write */
            if (*half_count < MAX_HALVES) {
                halves[(*half_count)++] = half;
            }
            half_began += half;
            half = divisor / 2 > 0 ? divisor / 2 : 1;
        }
        if (o.changed && !o.gate) {
            return now;
        }
        if (o.changed) {
            divisor = o.divisor;
            if (o.restart) {
                half_began = now;
                half = divisor / 2;
            }
        }
        now += every;
    }
    return 0;
}

/* An interrupt cannot keep up with a step every 35 clocks, and it does not have to. */
static void test_effects_sound_the_same(void)
{
    const uint32_t close = HOST_SOUND_CLOCKS / 5000; /* 0.2 ms */
    static uint32_t exact[MAX_HALVES], ours[MAX_HALVES];

    for (int effect = SOUND_SHOT; effect <= SOUND_EXTRA_LIFE; effect++) {
        struct host_tone tones[EFFECT_MAX_TONES];
        int count = effect_tones((enum sound_effect)effect, SWEEP_STEP_CLOCKS, tones), exact_count, our_count;
        uint32_t exact_length = listen(tones, count, SWEEP_STEP_CLOCKS, exact, &exact_count);
        uint32_t length = listen(tones, count, FAST, ours, &our_count);

        CHECK(length > 0 && exact_length > 0);
        CHECK(labs((long)length - (long)exact_length) < (long)close * 3 / 2);
        if (effect == SOUND_DYING) {
            continue; /* begins far above what anybody hears */
        }
        for (int i = 0; i < 8 && i < exact_count && i < our_count; i++) {
            CHECK(labs((long)ours[i] - (long)exact[i]) < (long)close);
        }
        CHECK(abs(our_count - exact_count) <= 1);
    }
}

int main(void)
{
    test_plain_tones();
    test_repeating_does_not_drift();
    test_sweep();
    test_odd_lists();
    test_effects_sound_the_same();
    return check_result();
}
