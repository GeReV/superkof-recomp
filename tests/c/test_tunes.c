/* The tunes and effects as tones. tests/tools/test_sound.py compares the notes with the Pascal. */
#include "game/tunes.h"

#include "tests/c/check.h"

static struct host_tone tones[HOST_MAX_TONES];

static bool is_tone(const struct host_tone *tone, int divisor, int step, int steps, uint32_t step_clocks)
{
    return tone->divisor == divisor && tone->step == step && tone->steps == steps && tone->step_clocks == step_clocks;
}

static void test_tunes(void)
{
    CHECK(tune_note_count(TUNE_TITLE) == 53);
    CHECK(tune_note_count(TUNE_HIGH_SCORE) == 55);
    CHECK(tune_note_count(TUNE_VICTORY) == 62);

    int count = tune_tones(TUNE_TITLE, tones);
    CHECK(count == 55); /* two rests */
    CHECK(is_tone(&tones[0], 2838, 0, 1, 3 * 65536));
    CHECK(is_tone(&tones[25], 3789, 0, 1, 15 * 65536));
    CHECK(is_tone(&tones[26], 0, 0, 1, 65536)); /* a rest of three ticks is silent for one */
    CHECK(is_tone(&tones[27], 3789, 0, 1, 2 * 65536));
    CHECK(is_tone(&tones[53], 0, 0, 1, 65536));
    CHECK(is_tone(&tones[54], 4253, 0, 1, 2 * 65536));

    for (int tune = 0; tune < TUNE_COUNT; tune++) {
        uint32_t ticks = 0;
        uint32_t clocks = 0;
        for (int i = 0; i < tune_note_count((enum tune)tune); i++) {
            ticks += tune_notes((enum tune)tune)[i].ticks;
        }
        count = tune_tones((enum tune)tune, tones);
        for (int i = 0; i < count; i++) {
            clocks += tones[i].step_clocks;
        }
        CHECK(count <= HOST_MAX_TONES && clocks == ticks * 65536);
    }
}

static void test_effects(void)
{
    static const struct {
        enum sound_effect effect;
        int divisor, step, steps;
    } sweeps[] = {
        {SOUND_SHOT, 3000, -2, 1001},  {SOUND_LAND, 10000, -1, 1001}, {SOUND_HIT, 9000, 4, 1001},
        {SOUND_STOMP, 9000, 2, 2001},  {SOUND_DYING, 10, 100, 100},   {SOUND_LOCKED, 1000, 20, 51}
    };

    for (int i = 0; i < 6; i++) {
        CHECK(effect_tones(sweeps[i].effect, 35, tones) == 1);
        CHECK(is_tone(&tones[0], sweeps[i].divisor, sweeps[i].step, sweeps[i].steps, 35));
    }
    CHECK(effect_tones(SOUND_LAND, 10, tones) == 1 && tones_length_ms(tones, 1) == 9);
    CHECK(effect_tones(SOUND_EXTRA_LIFE, 10, tones) == 3);
    for (int i = 0; i < 3; i++) {
        CHECK(is_tone(&tones[i], 4000 - 1000 * i, 0, 1, 119318));
    }
    uint32_t length = tones_length_ms(tones, 3);
    CHECK(length == 300 || length == 301);
}

int main(void)
{
    test_tunes();
    test_effects();
    return check_result();
}
