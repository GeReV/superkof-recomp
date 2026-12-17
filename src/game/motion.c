#include "game/motion.h"

#include "game/ahead.h"
#include "game/notice.h"
#include "game/quick.h"
#include "host/host.h"

enum {
    MIN_SLIDE_MS = 50, /* a late key must not make anything jump; the slide then runs on past the update */
};

bool motion_is_smooth(const game_t *g)
{
    return g->smooth && !g->original;
}

void motion_set_frame_rate(game_t *g, unsigned fps)
{
    pacer_start(&g->motion.pacer, fps, host_set_frame_rate(fps), host_time_ms());
}

/* Where the look-ahead sees things at the next update. With fast movement the player is not among them, and without
 * smooth motion only the player's looks are taken from it. */
static const scene_t *scene_to_reach(const game_t *g, const scene_t *current)
{
    static scene_t mixed;
    const scene_t *next = ahead_scene(g);

    if (next == NULL) {
        return current;
    }
    if (!quick_is_running(g)) {
        return next;
    }
    if (motion_is_smooth(g)) {
        mixed = *next;
        quick_hold_player(&mixed, current);
        return &mixed;
    }
    mixed = *current;
    for (int i = 0; i < mixed.count; i++) {
        scene_sprite_t *sprite = &mixed.sprites[i];
        for (int j = 0; j < next->count; j++) {
            if ((sprite->id == ID_PLAYER || sprite->id == ID_COMPANION) && next->sprites[j].id == sprite->id) {
                *sprite = next->sprites[j];
            }
        }
    }
    quick_hold_player(&mixed, current);
    return &mixed;
}

static int progress_at(const motion_t *m, uint32_t time)
{
    int32_t passed = (int32_t)(time - m->start_ms);
    int32_t length = (int32_t)(m->end_ms - m->start_ms);

    if (passed <= 0) {
        return 0;
    }
    return passed < length ? (int)(passed * SLIDE_END / length) : SLIDE_END;
}

/* Turns everything towards the next update, from where it is on the screen at this time. */
static void aim(game_t *g, uint32_t time)
{
    motion_t *m = &g->motion;

    if (scene_count(&g->scenes) == 0) {
        m->active = false;
        return;
    }
    const scene_t *current = scene_finished(&g->scenes, 0);
    const scene_t *next = current;
    if (!m->in_title) {
        next = scene_to_reach(g, current);
    } else if (scene_count(&g->scenes) == 2) {
        current = scene_finished(&g->scenes, 1);
    }
    if (!m->active) {
        slide_stay(&m->slide, m->in_title ? next : current); /* what the screen shows already */
        m->start_ms = m->end_ms = time;
        m->active = true;
        m->composed = false;
    }
    if (slide_goes_to(&m->slide, next)) {
        m->slide.to = *next; /* the same places, perhaps other pictures: slide on undisturbed */
        return;
    }
    if (!motion_is_smooth(g)) {
        slide_stay(&m->slide, next); /* only the player moves between the updates */
        return;
    }
    slide_turn(&m->slide, progress_at(m, time), current, next);

    uint32_t next_update_ms = g->update_at_ms + UPDATE_MS;
    m->start_ms = time;
    m->end_ms = time + MIN_SLIDE_MS;
    if ((int32_t)(next_update_ms - m->end_ms) > 0) {
        m->end_ms = next_update_ms;
    }
}

void motion_update_done(game_t *g)
{
    const motion_t *m = &g->motion;
    uint32_t time = host_time_ms();

    if (m->active && (int32_t)(g->update_at_ms - m->start_ms) >= 0) {
        time = g->update_at_ms; /* slides join where the tick began, so a late picture does not shift them */
    }
    aim(g, time);
}

void motion_keys_changed(game_t *g)
{
    if (g->motion.active) {
        aim(g, host_time_ms());
    }
}

static const uint8_t *picture_now(game_t *g)
{
    motion_t *m = &g->motion;

    if (!m->active) {
        aim(g, host_time_ms()); /* smooth motion was just switched on */
    }
    if (!m->active) {
        return render_shown_pixels(&g->renderer);
    }
    m->composed = true;
    uint32_t time = host_time_ms();
    if (quick_is_running(g)) {
        static slide_t with_player;
        with_player = m->slide;
        quick_place_player(g, &with_player, time);
        return scene_compose(&with_player, &g->renderer, progress_at(m, time));
    }
    return scene_compose(&m->slide, &g->renderer, progress_at(m, time));
}

void motion_round(game_t *g)
{
    pacer_t *pacer = &g->motion.pacer;

    if (pacer_is_due(pacer, host_time_ms())) {
        notice_present(g, picture_now(g));
    } else if (pacer->refresh > 0) {
        bool again = g->motion.active && g->motion.composed;
        notice_present(g, again ? g->renderer.pages[COMPOSED_PAGE] : render_shown_pixels(&g->renderer));
    }
    host_sleep_ms(pacer_sleep_ms(pacer, host_time_ms()));
}

void motion_stop(game_t *g)
{
    g->motion.active = false;
}
