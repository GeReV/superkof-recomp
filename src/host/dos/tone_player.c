#include "host/dos/tone_player.h"

static uint32_t length_of(const struct host_tone *tone)
{
    return tone->steps * tone->step_clocks;
}

void tone_player_play(struct tone_player *p, const struct host_tone *tones, int count, bool repeat)
{
    bool has_length = false;

    for (int i = 0; i < count && i < HOST_MAX_TONES; i++) {
        p->tones[i] = tones[i];
        has_length = has_length || length_of(&tones[i]) > 0;
    }
    p->count = !has_length ? 0 : count < HOST_MAX_TONES ? count : HOST_MAX_TONES;
    p->repeat = repeat;
    p->tone = 0;
    p->passed = 0;
    p->begun = false;
}

void tone_player_stop(struct tone_player *p)
{
    p->count = 0;
}

bool tone_player_has_sweep(const struct tone_player *p)
{
    for (int i = 0; i < p->count; i++) {
        if (p->tones[i].steps > 1) {
            return true;
        }
    }
    return false;
}

static void find_tone(struct tone_player *p)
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

struct tone_output tone_player_advance(struct tone_player *p, uint32_t clocks)
{
    struct tone_output output = {false, false, false, 0};

    p->passed += clocks;
    find_tone(p);
    if (p->count > 0) {
        const struct host_tone *tone = &p->tones[p->tone];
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
