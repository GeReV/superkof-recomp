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
    scene->set = set;
    scene->map = *map;
    scene->frame_counter = frame_counter;
    scene->scroll_x = scroll_col * COLUMN_W;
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
static int32_t slide(int32_t from, int32_t to, int progress)
{
    return to + (from - to) * (SLIDE_END - progress) / SLIDE_END;
}

static const struct scene_sprite *find_sprite(const struct scene *scene, uint32_t id)
{
    for (int i = 0; i < scene->count; i++) {
        if (scene->sprites[i].id == id) {
            return &scene->sprites[i];
        }
    }
    return NULL;
}

/* Where the sprite slides from: its own place if it should not slide. */
static const struct scene_sprite *slide_start(const struct scene *previous, const struct scene_sprite *sprite)
{
    if (sprite->id == 0) {
        return sprite;
    }
    const struct scene_sprite *before = find_sprite(previous, sprite->id);
    if (before == NULL || labs((long)before->x - sprite->x) > MAX_SLIDE_PIXELS ||
        labs((long)before->y - sprite->y) > MAX_SLIDE_PIXELS) {
        return sprite;
    }
    return before;
}

const uint8_t *scene_compose(const struct scene_recorder *s, struct renderer *r, int progress)
{
    assert(progress >= 0 && progress <= SLIDE_END);
    if (s->finished == 0) {
        return render_shown_pixels(r);
    }
    const struct scene *current = scene_finished(s, 0);
    const struct scene *previous = s->finished == 2 ? scene_finished(s, 1) : current;
    uint8_t draw_page = r->draw_page;

    if (labs((long)previous->scroll_x - current->scroll_x) > MAX_SLIDE_PIXELS) {
        previous = current; /* a cut */
    }

    memcpy(r->pages[COMPOSED_PAGE], r->pages[r->shown_page], sizeof r->pages[COMPOSED_PAGE]);
    r->draw_page = COMPOSED_PAGE;
    int32_t scroll_x = slide(previous->scroll_x, current->scroll_x, progress);
    render_playfield_at(r, current->set, &current->map, scroll_x, current->frame_counter);
    for (int i = 0; i < current->count; i++) {
        const struct scene_sprite *sprite = &current->sprites[i];
        const struct scene_sprite *from = slide_start(previous, sprite);
        render_sprite_at(r, sprite->frame, slide(from->x, sprite->x, progress) + sprite->offset_x - scroll_x,
                         slide(from->y, sprite->y, progress) + sprite->offset_y);
    }
    r->draw_page = draw_page;
    return r->pages[COMPOSED_PAGE];
}
