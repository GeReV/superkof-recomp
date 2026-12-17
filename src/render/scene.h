/* scene.h: smooth motion. Remembers what the last two updates drew in the playfield, and draws pictures on the way from
 * one scene to another.
 *
 * Nothing here is part of the game: the game only writes scenes and never reads them. Positions are in pixels of the
 * level. */
#ifndef SUPERKOF_RENDER_SCENE_H
#define SUPERKOF_RENDER_SCENE_H

#include "render/render.h"

enum {
    SLIDE_END = 256, /* progress runs from 0, where the slide starts, to this */
    MAX_SLIDE_PIXELS = 32, /* what moves further in one update has jumped; the fastest fall is 24 */
    MAX_SCENE_SPRITES = 48
};

typedef struct scene_sprite {
    uint32_t id; /* the same from scene to scene; 0 never slides */
    const sprite_frame_t *frame;
    int32_t x, y;
    int16_t offset_x, offset_y; /* added to the position, and never slides */
} scene_sprite_t;

typedef struct scene {
    const image_view_t *picture; /* behind the sprites instead of a level's tiles, or NULL */
    const tile_set_t *set;
    level_map_t map; /* a copy: it may change after it was drawn */
    unsigned frame_counter;
    int32_t scroll_x;
    scene_sprite_t sprites[MAX_SCENE_SPRITES]; /* in drawing order */
    int count;
} scene_t;

typedef struct scene_recorder {
    scene_t scenes[3]; /* the last two finished ones and the one being recorded */
    uint8_t recording; /* the current scene is the one before it, round the ring */
    uint8_t finished; /* 0 to 2 */
} scene_recorder_t;

/* From wherever things are on the screen to a scene. */
typedef struct slide {
    scene_t to;
    int32_t from_scroll_x;
    int32_t from_x[MAX_SCENE_SPRITES], from_y[MAX_SCENE_SPRITES]; /* of the sprites of "to" */
} slide_t;

/* Forgets the finished scenes. One being recorded goes on. */
void scene_reset(scene_recorder_t *s);

/* Starts a scene, and drops one that was started but not ended. scroll_col is in columns. */
void scene_begin(scene_recorder_t *s,
                 const tile_set_t *set,
                 const level_map_t *map,
                 int scroll_col,
                 unsigned frame_counter);

/* The same for a scene in front of a full-size picture, which does not scroll. */
void scene_begin_picture(scene_recorder_t *s, const image_view_t *picture);

/* A full scene ignores further sprites. */
void scene_add(scene_recorder_t *s, const scene_sprite_t *sprite);
void scene_end(scene_recorder_t *s);

/* How many finished scenes there are: 0, 1 or 2. */
int scene_count(const scene_recorder_t *s);

/* The scene that was finished last (0) or the one before it (1). scene_count says whether they exist. */
const scene_t *scene_finished(const scene_recorder_t *s, int updates_ago);

/* Everything stands where this scene has it. */
void slide_stay(slide_t *slide, const scene_t *scene);

/* Is this scene the one the slide ends on, as far as places go? */
bool slide_goes_to(const slide_t *slide, const scene_t *scene);

/* Changes course: what is at some place at this progress goes on from there to its place in "next". The update from
 * "current" to "next" decides what has jumped, or is new, and therefore is at its new place at once. */
void slide_turn(slide_t *slide, int progress, const scene_t *current, const scene_t *next);

/* Returns the shown page with the playfield redrawn as it is at this progress, 0 to SLIDE_END. */
const uint8_t *scene_compose(const slide_t *slide, renderer_t *r, int progress);

#endif
