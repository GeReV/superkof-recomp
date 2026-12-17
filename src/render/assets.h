/* assets.h: everything the extractor in src/extract wrote, loaded and checked at start-up. */
#ifndef SUPERKOF_RENDER_ASSETS_H
#define SUPERKOF_RENDER_ASSETS_H

#include <stddef.h>
#include <stdint.h>

#include "render/image.h"
#include "render/palette.h"

enum {
    SPRITE_COUNT = 44,
    MAX_SPRITE_FRAMES = 13,
    PROJECTILE_COUNT = 6,
    DIGIT_COUNT = 10,
    TILE_SET_COUNT = 6,
    MAX_TILES = 85,
    MAX_TILE_FRAMES = 4,
    TILE_SIZE = 16,
    LEVEL_COUNT = 20,
    MIN_MAP_COLS = 12, /* the playfield's width */
    MAX_MAP_COLS = 201,
    MAP_ROWS = 10,
    PICTURE_W = 192,
    PICTURE_H = 160
};

typedef enum picture_id { PICTURE_HELP, PICTURE_MAP, PICTURE_TITLE, PICTURE_VICTORY, PICTURE_COUNT } picture_id_t;

enum { ASSET_IMAGE_COUNT = SPRITE_COUNT + 2 + TILE_SET_COUNT + PICTURE_COUNT };

typedef struct sprite_frame {
    image_view_t view;
    int16_t draw_dx, draw_dy; /* drawing offset in pixels, for repainted art of another size */
    int16_t cols, rows;       /* collision size: 8-pixel columns, pixel rows. Never taken from the image. */
} sprite_frame_t;

typedef struct sprite {
    int frame_count;
    sprite_frame_t frames[MAX_SPRITE_FRAMES]; /* frames[0] is the original's frame 1 */
} sprite_t;

typedef struct tile {
    uint8_t frame_count, attribute;
    image_view_t frames[MAX_TILE_FRAMES];
} tile_t;

typedef struct tile_set {
    int tile_count;
    tile_t tiles[MAX_TILES];
} tile_set_t;

typedef struct level_map {
    int width;
    uint8_t tiles[MAX_MAP_COLS][MAP_ROWS];
} level_map_t;

typedef struct assets {
    palette_t palette;
    sprite_t sprites[SPRITE_COUNT];
    sprite_frame_t projectiles[PROJECTILE_COUNT];
    sprite_frame_t digits[DIGIT_COUNT];
    tile_set_t tile_sets[TILE_SET_COUNT];
    image_view_t pictures[PICTURE_COUNT];
    level_map_t levels[LEVEL_COUNT];
    image_t images[ASSET_IMAGE_COUNT]; /* owns the pixels the views point into */
    int image_count;
} assets_t;

/* level_tile_set gives each level's 0-based tile set, to check the maps' tile numbers.
 * Returns NULL on failure, with a message that names the file and the problem. */
assets_t *assets_load(const char *directory, const uint8_t level_tile_set[LEVEL_COUNT], char *error,
                           size_t error_size);

void assets_free(assets_t *assets);

#endif
