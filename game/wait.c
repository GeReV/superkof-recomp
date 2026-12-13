#include "game/wait.h"

#include <stdlib.h>

#include "game/ahead.h"
#include "game/motion.h"
#include "host/host.h"

enum { POLL_MS = 5, PRESENT_EVERY_MS = 50, TICKS_PER_UPDATE = 2 };
enum { SLIDE_PICTURE_MS = 4 /* for hosts that do not wait for the display */ };

/* The PC's clock interrupt: CLOCK_HZ / 65536 ticks a second. */
#define CLOCK_HZ 1193182u
#define CLOCKS_PER_TICK_MS 65536000u /* 65536 clocks, times 1000 because time comes in milliseconds */

static uint8_t tick_now(void)
{
    return (uint8_t)((uint64_t)host_time_ms() * CLOCK_HZ / CLOCKS_PER_TICK_MS);
}

/* When the running tick began. */
static uint32_t tick_start_ms(void)
{
    uint32_t now = host_time_ms();
    return now - (uint32_t)((uint64_t)now * CLOCK_HZ % CLOCKS_PER_TICK_MS / CLOCK_HZ);
}

static void present(struct game *g)
{
    motion_stop(g);
    host_present(render_shown_pixels(&g->renderer), g->assets->palette.rgb);
}

/* Returns true if it pressed a key. */
static bool repeat_held_key(struct game *g)
{
    uint32_t now = host_time_ms();

    if (g->repeat_key == 0 || (int32_t)(now - g->repeat_at_ms) < 0) {
        return false;
    }
    keys_press(&g->keys, g->repeat_key);
    g->repeat_at_ms += REPEAT_INTERVAL_MS;
    if ((int32_t)(now - g->repeat_at_ms) >= 0) {
        g->repeat_at_ms = now + REPEAT_INTERVAL_MS; /* far behind: do not catch up */
    }
    return true;
}

/* Returns true if a key changed. */
static bool take_events(struct game *g)
{
    struct host_event event;
    bool changed = false;

    while (host_poll_event(&event)) {
        if (event.type != HOST_EVENT_QUIT && event.scan_code == SCAN_F9) { /* never reaches the game */
            if (event.type == HOST_EVENT_KEY_DOWN) {
                g->smooth = !g->smooth;
                keys_update_done(&g->keys); /* no tap waits for an update any longer */
            }
            continue;
        }
        changed = true;
        switch (event.type) {
        case HOST_EVENT_KEY_DOWN:
            keys_press(&g->keys, event.scan_code);
            if (g->key_repeat) {
                g->repeat_key = event.scan_code;
                g->repeat_at_ms = host_time_ms() + REPEAT_DELAY_MS;
            }
            break;
        case HOST_EVENT_KEY_UP:
            if (g->motion.active) {
                keys_release_after_update(&g->keys, event.scan_code); /* it shows already: it has to happen */
            } else {
                keys_release(&g->keys, event.scan_code);
            }
            if (g->repeat_key == event.scan_code) {
                g->repeat_key = 0;
            }
            break;
        case HOST_EVENT_QUIT:
            game_quit(g);
            break;
        }
    }
    if (repeat_held_key(g)) {
        changed = true;
    }
    return changed;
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

/* One round of a room's wait with smooth motion. Showing a picture usually waits for the display. */
static void idle_sliding(struct game *g)
{
    uint32_t begin = host_time_ms();

    motion_present(g);
    uint32_t took = host_time_ms() - begin;
    host_sleep_ms(took < SLIDE_PICTURE_MS ? SLIDE_PICTURE_MS - took : 1);
    if (take_events(g)) {
        motion_keys_changed(g);
    }
}

bool wait_update(struct game *g, enum game_place place)
{
    bool leave = false;

    ahead_leave(g);
    keys_update_done(&g->keys);
    if (g->hooks.before_update != NULL) {
        leave = g->hooks.before_update(g, place, g->hooks.context);
    }
    take_events(g);
    if (leave) {
        return true;
    }

    uint32_t presented_at_ms = host_time_ms();
    if (place == PLACE_ROOM && g->smooth) {
        motion_update_done(g);
        idle_sliding(g); /* at least once, even when the next update is already due */
    } else {
        present(g);
    }
    /* The original compares single bytes, so an update that meets the counter's wrap-around comes a tick early. */
    while (abs(tick_now() - g->last_tick) < TICKS_PER_UPDATE) {
        if (place == PLACE_ROOM && g->smooth) {
            idle_sliding(g);
        } else {
            idle(g, &presented_at_ms, POLL_MS);
        }
    }
    g->update_at_ms = tick_start_ms();
    g->last_tick = tick_now();
    return false;
}

void wait_ms(struct game *g, unsigned ms)
{
    ahead_leave(g);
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
    ahead_leave(g);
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
