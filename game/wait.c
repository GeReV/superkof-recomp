#include "game/wait.h"

#include <stdlib.h>

#include "game/ahead.h"
#include "game/motion.h"
#include "game/notice.h"
#include "game/quick.h"
#include "game/sound.h"
#include "host/host.h"

enum { POLL_MS = 5, PRESENT_EVERY_MS = 50, TICKS_PER_UPDATE = 2 };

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
    notice_present(g, render_shown_pixels(&g->renderer));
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

static void switch_improvement(struct game *g, uint8_t scan_code)
{
    switch (scan_code) {
    case SCAN_F6:
        motion_set_frame_rate(g, g->motion.pacer.fps == FASTER_FPS ? DEFAULT_FPS : FASTER_FPS);
        notice_show(g, g->motion.pacer.fps == FASTER_FPS ? "60 FPS" : "30 FPS");
        break;
    default:
        g->smooth = !g->smooth;
        notice_show(g, g->smooth ? "SMOOTH ON" : "SMOOTH OFF");
        break;
    }
}

/* The keys that switch the improvements. They never reach the game. */
static bool switch_mode(struct game *g, const struct host_event *event)
{
    bool is_switch = event->scan_code == SCAN_F6 || event->scan_code == SCAN_F8 || event->scan_code == SCAN_F9;

    if (event->type == HOST_EVENT_QUIT || !is_switch) {
        return false;
    }
    if (event->type == HOST_EVENT_KEY_DOWN) {
        if (event->scan_code == SCAN_F9) {
            g->original = !g->original;
            sound_mode_changed(g);
            notice_show(g, g->original ? "ORIGINAL" : "IMPROVED");
        } else if (g->original) {
            notice_show(g, "ORIGINAL"); /* where there is nothing to switch */
        } else {
            switch_improvement(g, event->scan_code);
        }
        keys_update_done(&g->keys); /* no tap waits for an update any longer */
    }
    return true;
}

/* Returns true if a key changed. */
static bool take_events(struct game *g)
{
    struct host_event event;
    bool changed = false;

    while (host_poll_event(&event)) {
        if (switch_mode(g, &event)) {
            continue;
        }
        changed = true;
        switch (event.type) {
        case HOST_EVENT_KEY_DOWN:
            keys_press(&g->keys, event.scan_code);
            quick_key_down(g, event.scan_code);
            if (g->key_repeat) {
                g->repeat_key = event.scan_code;
                g->repeat_at_ms = host_time_ms() + REPEAT_DELAY_MS;
            }
            break;
        case HOST_EVENT_KEY_UP:
            if (g->motion.active && !quick_key_up(g, event.scan_code)) {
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

/* A landing is heard when it is seen, not at the next update. Returns true if the player moved. */
static bool take_quick_steps(struct game *g)
{
    bool moved = quick_take_steps(g);

    if (quick_is_running(g)) {
        sound_play_queued(g);
    }
    return moved;
}

/* One round of an update's wait with smooth motion. */
static void idle_sliding(struct game *g)
{
    if (take_quick_steps(g)) {
        motion_keys_changed(g);
    }
    motion_round(g);
    if (take_events(g)) {
        motion_keys_changed(g);
    }
}

static bool is_sliding(const struct game *g, enum game_place place)
{
    return motion_is_smooth(g) || (place == PLACE_ROOM && quick_is_running(g));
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
    g->motion.in_title = place == PLACE_TITLE; /* always: the improved game may begin during this wait */
    if (place == PLACE_ROOM) {
        quick_wait_begins(g);
    }
    if (is_sliding(g, place)) {
        motion_update_done(g);
        idle_sliding(g); /* at least once, even when the next update is already due */
    } else {
        present(g);
    }
    /* The original compares single bytes, so an update that meets the counter's wrap-around comes a tick early. */
    while (abs(tick_now() - g->last_tick) < TICKS_PER_UPDATE) {
        if (is_sliding(g, place)) {
            idle_sliding(g);
        } else {
            idle(g, &presented_at_ms, POLL_MS);
        }
    }
    g->update_at_ms = tick_start_ms();
    g->last_tick = tick_now();
    if (place == PLACE_ROOM) {
        take_quick_steps(g);
    }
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
