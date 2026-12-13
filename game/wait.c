#include "game/wait.h"

#include <stdlib.h>

#include "host/host.h"

enum { POLL_MS = 5, PRESENT_EVERY_MS = 50, TICKS_PER_UPDATE = 2 };

/* The PC's clock interrupt: 1193182 / 65536 ticks a second. */
static uint8_t tick_now(void)
{
    return (uint8_t)((uint64_t)host_time_ms() * 1193182u / 65536000u);
}

static void present(const struct game *g)
{
    host_present(render_shown_pixels(&g->renderer), g->assets->palette.rgb);
}

static void repeat_held_key(struct game *g)
{
    uint32_t now = host_time_ms();

    if (g->repeat_key == 0 || (int32_t)(now - g->repeat_at_ms) < 0) {
        return;
    }
    keys_press(&g->keys, g->repeat_key);
    g->repeat_at_ms += REPEAT_INTERVAL_MS;
    if ((int32_t)(now - g->repeat_at_ms) >= 0) {
        g->repeat_at_ms = now + REPEAT_INTERVAL_MS; /* far behind: do not catch up */
    }
}

static void take_events(struct game *g)
{
    struct host_event event;

    while (host_poll_event(&event)) {
        switch (event.type) {
        case HOST_EVENT_KEY_DOWN:
            keys_press(&g->keys, event.scan_code);
            if (g->key_repeat) {
                g->repeat_key = event.scan_code;
                g->repeat_at_ms = host_time_ms() + REPEAT_DELAY_MS;
            }
            break;
        case HOST_EVENT_KEY_UP:
            keys_release(&g->keys, event.scan_code);
            if (g->repeat_key == event.scan_code) {
                g->repeat_key = 0;
            }
            break;
        case HOST_EVENT_QUIT:
            game_quit();
            break;
        }
    }
    repeat_held_key(g);
}

/* One round of a wait. */
static void idle(struct game *g, uint32_t *presented_at_ms, unsigned ms)
{
    if (host_time_ms() - *presented_at_ms >= PRESENT_EVERY_MS) {
        present(g);
        *presented_at_ms = host_time_ms();
    }
    host_sleep_ms(ms);
    take_events(g);
}

bool wait_update(struct game *g, enum game_place place)
{
    bool leave = false;
    if (g->hooks.before_update != NULL) {
        leave = g->hooks.before_update(g, place, g->hooks.context);
    }
    take_events(g);
    if (leave) {
        return true;
    }

    uint32_t presented_at_ms = host_time_ms();
    present(g);
    /* The original compares single bytes, so an update that meets the counter's wrap-around comes a tick early. */
    while (abs(tick_now() - g->last_tick) < TICKS_PER_UPDATE) {
        idle(g, &presented_at_ms, POLL_MS);
    }
    g->last_tick = tick_now();
    return false;
}

void wait_ms(struct game *g, unsigned ms)
{
    uint32_t start_ms = host_time_ms();
    uint32_t presented_at_ms = start_ms;

    take_events(g);
    present(g);
    for (;;) {
        uint32_t passed = host_time_ms() - start_ms;
        if (passed >= ms) {
            return;
        }
        unsigned left = ms - (unsigned)passed;
        idle(g, &presented_at_ms, left < POLL_MS ? left : POLL_MS);
    }
}

uint8_t wait_key(struct game *g)
{
    uint32_t presented_at_ms = host_time_ms();

    scene_reset(&g->scenes); /* a picture or a long pause: nothing to slide from */
    take_events(g);
    if (g->hooks.before_key_wait != NULL) {
        g->hooks.before_key_wait(g, g->hooks.context);
    }
    present(g);
    while (!keys_pending(&g->keys)) {
        idle(g, &presented_at_ms, POLL_MS);
    }
    return keys_take(&g->keys);
}
