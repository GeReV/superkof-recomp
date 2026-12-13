#include "render/scene.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>

enum { RING_SIZE = 3 };

const struct scene *scene_finished(const struct scene_recorder *s, int updates_ago)
{
    return &s->scenes[(s->recording + RING_SIZE - 1 - updates_ago) % RING_SIZE];
}

void scene_reset(struct scene_recorder *s)
{
    s->recording %= RING_SIZE;
    s->finished = 0;
}

void scene_begin(struct scene_recorder *s, const struct tile_set *set, const struct level_map *map, int scroll_col,
                 unsigned frame_counter)
{
    struct scene *scene = &s->scenes[s->recording];
    scene->picture = NULL;
    scene->set = set;
    scene->map = *map;
    scene->frame_counter = frame_counter;
    scene->scroll_x = scroll_col * COLUMN_W;
    scene->count = 0;
}

void scene_begin_picture(struct scene_recorder *s, const struct image_view *picture)
{
    struct scene *scene = &s->scenes[s->recording];
    scene->picture = picture;
    scene->set = NULL;
    scene->frame_counter = 0;
    scene->scroll_x = 0;
    scene->count = 0;
}

void scene_add(struct scene_recorder *s, const struct scene_sprite *sprite)
{
    struct scene *scene = &s->scenes[s->recording];
    if (scene->count < MAX_SCENE_SPRITES) {
        scene->sprites[scene->count++] = *sprite;
    }
}

void scene_end(struct scene_recorder *s)
{
    s->recording = (uint8_t)((s->recording + 1) % RING_SIZE);
    if (s->finished < 2) {
        s->finished++;
    }
}

int scene_count(const struct scene_recorder *s)
{
    return s->finished;
}

/* Equal moves give equal results, so a sprite that moves with the camera stands still on the screen. */
static int32_t between(int32_t from, int32_t to, int progress)
{
    return to + (from - to) * (SLIDE_END - progress) / SLIDE_END;
}

static int find_sprite(const struct scene *scene, uint32_t id)
{
    for (int i = 0; i < scene->count; i++) {
        if (scene->sprites[i].id == id) {
            return i;
        }
    }
    return -1;
}

static bool is_jump(int32_t from, int32_t to)
{
    return labs((long)from - to) > MAX_SLIDE_PIXELS;
}

void slide_stay(struct slide *slide, const struct scene *scene)
{
    slide->to = *scene;
    slide->from_scroll_x = scene->scroll_x;
    for (int i = 0; i < scene->count; i++) {
        slide->from_x[i] = scene->sprites[i].x;
        slide->from_y[i] = scene->sprites[i].y;
    }
}

bool slide_goes_to(const struct slide *slide, const struct scene *scene)
{
    const struct scene *to = &slide->to;

    if (to->picture != scene->picture || to->set != scene->set || to->scroll_x != scene->scroll_x ||
        to->count != scene->count) {
        return false;
    }
    for (int i = 0; i < to->count; i++) {
        const struct scene_sprite *a = &to->sprites[i];
        const struct scene_sprite *b = &scene->sprites[i];
        if (a->id != b->id || a->x != b->x || a->y != b->y) {
            return false;
        }
    }
    return true;
}

/* Does the sprite, number i of "next", slide? Only if it was there in the current scene and has not jumped since. */
static bool is_sliding(const struct scene *current, const struct scene *next, int i)
{
    const struct scene_sprite *sprite = &next->sprites[i];
    int before = sprite->id != 0 ? find_sprite(current, sprite->id) : -1;

    return before >= 0 && !is_jump(current->sprites[before].x, sprite->x) &&
           !is_jump(current->sprites[before].y, sprite->y);
}

void slide_turn(struct slide *slide, int progress, const struct scene *current, const struct scene *next)
{
    static struct slide shown; /* what is on the screen now */

    assert(progress >= 0 && progress <= SLIDE_END);
    shown = *slide;
    slide_stay(slide, next);
    if (is_jump(current->scroll_x, next->scroll_x)) {
        return; /* a cut */
    }
    slide->from_scroll_x = between(shown.from_scroll_x, shown.to.scroll_x, progress);
    for (int i = 0; i < next->count; i++) {
        if (!is_sliding(current, next, i)) {
            continue;
        }
        int at = find_sprite(&shown.to, next->sprites[i].id);
        if (at >= 0) {
            slide->from_x[i] = between(shown.from_x[at], shown.to.sprites[at].x, progress);
            slide->from_y[i] = between(shown.from_y[at], shown.to.sprites[at].y, progress);
        } else {
            /* It was about to vanish, and now is not. */
            const struct scene_sprite *before = &current->sprites[find_sprite(current, next->sprites[i].id)];
            slide->from_x[i] = before->x;
            slide->from_y[i] = before->y;
        }
    }
}

const uint8_t *scene_compose(const struct slide *slide, struct renderer *r, int progress)
{
    assert(progress >= 0 && progress <= SLIDE_END);
    const struct scene *to = &slide->to;
    uint8_t draw_page = r->draw_page;

    memcpy(r->pages[COMPOSED_PAGE], r->pages[r->shown_page], sizeof r->pages[COMPOSED_PAGE]);
    r->draw_page = COMPOSED_PAGE;
    int32_t scroll_x = between(slide->from_scroll_x, to->scroll_x, progress);
    if (to->picture != NULL) {
        render_picture(r, to->picture);
    } else {
        render_playfield_at(r, to->set, &to->map, scroll_x, to->frame_counter);
    }
    for (int i = 0; i < to->count; i++) {
        const struct scene_sprite *sprite = &to->sprites[i];
        render_sprite_at(r, sprite->frame, between(slide->from_x[i], sprite->x, progress) + sprite->offset_x - scroll_x,
                         between(slide->from_y[i], sprite->y, progress) + sprite->offset_y);
    }
    r->draw_page = draw_page;
    return r->pages[COMPOSED_PAGE];
}
