#include "game/sound.h"

/* evt_QueueSound, EMONKEY 1000:1611 */
void sound_queue_effect(struct game *g, enum sound_effect effect)
{
    if (g->sound_queue_count < SOUND_QUEUE_SIZE) {
        g->sound_queue[g->sound_queue_count] = (uint8_t)effect;
        g->sound_queue_count++;
    }
}

void sound_play_queued(struct game *g)
{
    g->sound_queue_count = 0;
}

void sound_play_tune(struct game *g, enum tune tune)
{
    (void)g;
    (void)tune;
}

void sound_stop_tune(struct game *g)
{
    (void)g;
}
