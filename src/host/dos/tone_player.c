#include "host/dos/tone_player.h"

static uint32_t length_of(const host_tone_t *tone)
{
    return tone->steps * tone->step_clocks;
}

void tone_player_play(tone_player_t *p, const host_tone_t *tones, int count, bool repeat)
{
    bool has_length = false;

    for (int i = 0; i < count && i < HOST_MAX_TONES; i++) {
        p->tones[i] = tones[i];
        has_length = has_length || length_of(&tones[i]) > 0;
    }

    if (!has_length) {
        p->count = 0;
    } else {
        p->count = count < HOST_MAX_TONES ? count : HOST_MAX_TONES;
    }

    p->repeat = repeat;
    p->tone = 0;
    p->passed = 0;
    p->begun = false;
}

void tone_player_stop(tone_player_t *p)
{
    p->count = 0;
}

bool tone_player_has_sweep(const tone_player_t *p)
{
    for (int i = 0; i < p->count; i++) {
        if (p->tones[i].steps > 1) {
            return true;
        }
    }
    return false;
}

static void find_tone(tone_player_t *p)
{
    while (p->count > 0 && p->passed >= length_of(&p->tones[p->tone])) {
        p->passed -= length_of(&p->tones[p->tone]);
        p->tone++;
        p->begun = false;
        if (p->tone == p->count) {
            p->tone = 0;
            p->count = p->repeat ? p->count : 0;
        }
    }
}

tone_output_t tone_player_advance(tone_player_t *p, uint32_t clocks)
{
    tone_output_t output = {false, false, false, 0};

    p->passed += clocks;
    find_tone(p);
    if (p->count > 0) {
        const host_tone_t *tone = &p->tones[p->tone];
        output.divisor = (uint16_t)(tone->divisor + (int)(p->passed / tone->step_clocks) * tone->step);
        output.gate = output.divisor != 0;
        output.restart = output.gate && !p->begun;
        p->begun = true;
    }
    output.changed = output.restart || output.gate != p->gate || (output.gate && output.divisor != p->divisor);
    p->gate = output.gate;
    p->divisor = output.divisor;
    return output;
}
