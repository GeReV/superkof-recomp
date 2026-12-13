/* scene.h: smooth motion. Remembers what the last two updates drew in the playfield, and draws the pictures between.
 *
 * Nothing here is part of the game: the game only writes scenes and never reads them. Positions are in pixels of the
 * level. */
#ifndef SUPERKOF_RENDER_SCENE_H
#define SUPERKOF_RENDER_SCENE_H

#include "render/render.h"

enum {
    SLIDE_END = 256,       /* progress runs from 0, the last update, to this, the current one */
    MAX_SLIDE_PIXELS = 32, /* what moves further in one update has jumped; the fastest fall is 24 */
    MAX_SCENE_SPRITES = 48
};

struct scene_sprite {
    uint32_t id; /* the same from scene to scene; 0 never slides */
    const struct sprite_frame *frame;
    int32_t x, y;
    int16_t offset_x, offset_y; /* added to the position, and never slides */
};

struct scene {
    const struct tile_set *set;
    struct level_map map; /* a copy: it may change after it was drawn */
    unsigned frame_counter;
    int32_t scroll_x;
    struct scene_sprite sprites[MAX_SCENE_SPRITES]; /* in drawing order */
    int count;
};

struct scene_recorder {
    struct scene scenes[3]; /* the last two finished ones and the one being recorded */
    uint8_t recording;      /* the current scene is the one before it, round the ring */
    uint8_t finished;       /* 0 to 2 */
};

/* Forgets the finished scenes. One being recorded goes on. */
void scene_reset(struct scene_recorder *s);

/* Starts a scene, and drops one that was started but not ended. scroll_col is in columns. */
void scene_begin(struct scene_recorder *s, const struct tile_set *set, const struct level_map *map, int scroll_col,
                 unsigned frame_counter);

/* A full scene ignores further sprites. */
void scene_add(struct scene_recorder *s, const struct scene_sprite *sprite);
void scene_end(struct scene_recorder *s);

/* How many finished scenes there are: 0, 1 or 2. Only two can slide. */
int scene_count(const struct scene_recorder *s);

/* The scene that was finished last (0) or the one before it (1). scene_count says whether they exist. */
const struct scene *scene_finished(const struct scene_recorder *s, int updates_ago);

/* Returns the shown page with the playfield redrawn as it is at this progress, 0 to SLIDE_END. Without a finished scene
 * that is the shown page itself. */
const uint8_t *scene_compose(const struct scene_recorder *s, struct renderer *r, int progress);

#endif
