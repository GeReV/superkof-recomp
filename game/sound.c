#include "game/sound.h"

#include "game/quick.h"
#include "game/wait.h"

/* evt_QueueSound, EMONKEY 1000:1611 */
void sound_queue_effect(struct game *g, enum sound_effect effect)
{
    if (g->sound_queue_count < SOUND_QUEUE_SIZE) {
        g->sound_queue[g->sound_queue_count] = (uint8_t)effect;
        g->sound_queue_count++;
    }
}

static bool is_jingle_playing(const struct game *g)
{
    return g->sound.jingle && (int32_t)(g->sound.jingle_end_ms - host_time_ms()) > 0;
}

/* Empties the queue into one list of tones. Returns how many. */
static int take_queued_tones(struct game *g, struct host_tone tones[SOUND_QUEUE_SIZE * EFFECT_MAX_TONES], bool *jingle)
{
    int count = 0;

    *jingle = false;
    for (int i = 0; i < g->sound_queue_count; i++) {
        enum sound_effect effect = (enum sound_effect)g->sound_queue[i];
        count += effect_tones(effect, SWEEP_STEP_CLOCKS, tones + count);
        *jingle |= effect == SOUND_EXTRA_LIFE;
    }
    g->sound_queue_count = 0;
    return count;
}

/* The end of game_PlayRoom's loop, EMONKEY 1000:369a, with evt_PlaySoundEffect, EMONKEY 1000:1542 */
void sound_play_queued(struct game *g)
{
    struct host_tone tones[SOUND_QUEUE_SIZE * EFFECT_MAX_TONES];
    bool jingle;
    int count = take_queued_tones(g, tones, &jingle);

    if (g->ahead || count == 0 || !g->sound_on || g->sound.tune_playing || is_jingle_playing(g)) {
        return;
    }
    uint32_t length_ms = tones_length_ms(tones, count);
    g->sound.jingle = jingle;
    g->sound.jingle_end_ms = host_time_ms() + length_ms;
    host_play_sound(tones, count, false);
    if (g->original && !quick_is_running(g)) { /* F9 may have come in the middle of fast movement */
        wait_ms(g, length_ms);
    }
}

/* snd_PlayTune, EMONKEY 1797:011e, where the original first asks whether the sound is on */
void sound_play_tune(struct game *g, enum tune tune)
{
    struct host_tone tones[HOST_MAX_TONES];

    if (g->ahead || !g->sound_on) {
        return;
    }
    g->sound.tune_playing = true;
    g->sound.tune = (uint8_t)tune;
    g->sound.jingle = false;
    host_play_sound(tones, tune_tones(tune, tones), true);
}

/* snd_Stop, EMONKEY 1797:0169. An effect goes on: in the improved game, one may still be heard when a level begins. */
void sound_stop_tune(struct game *g)
{
    if (!g->ahead && g->sound.tune_playing) {
        sound_stop_all(g);
    }
}

void sound_stop_all(struct game *g)
{
    if (g->ahead) {
        return;
    }
    g->sound.tune_playing = false;
    g->sound.jingle = false;
    host_stop_sound();
}

void sound_mode_changed(const struct game *g)
{
    host_soften_sound(!g->original);
}
