/* fake_assets.h: art for tests without MONKEY.RSC. The counts are the original's; sprites are 2 columns by 16 rows. */
#ifndef SUPERKOF_TESTS_FAKE_ASSETS_H
#define SUPERKOF_TESTS_FAKE_ASSETS_H

#include <string.h>

#include "game/level_data.h"
#include "render/assets.h"

enum { FAKE_SPRITE_COLOR = 4, FAKE_DIGIT_COLOR = 100, FAKE_TILE_COLOR = 120, FAKE_PICTURE_COLOR = 12 };

static struct assets fake;

/* A view of one colour. Pixels are shared by colour, so any size up to a picture's works. */
static struct image_view fake_view(uint8_t color, int width, int height)
{
    static uint8_t pixels[256][PICTURE_W];
    struct image_view view;
    memset(pixels[color], color, PICTURE_W);
    view.pixels = pixels[color];
    view.stride = 0;
    view.width = width;
    view.height = height;
    return view;
}

static struct sprite_frame fake_frame(uint8_t color, int cols, int rows)
{
    struct sprite_frame frame;
    memset(&frame, 0, sizeof frame);
    frame.view = fake_view(color, cols * 8, rows);
    frame.cols = (int16_t)cols;
    frame.rows = (int16_t)rows;
    return frame;
}

/* Digit d is colour 100 + d; tile t is colour 120 + t, in every set; every level is 14 columns of tile 0. */
static const struct assets *make_fake_assets(void)
{
    memset(&fake, 0, sizeof fake);
    for (int s = 0; s < SPRITE_COUNT; s++) {
        fake.sprites[s].frame_count = sprite_frame_counts[s];
        for (int f = 0; f < sprite_frame_counts[s]; f++) {
            fake.sprites[s].frames[f] = fake_frame(FAKE_SPRITE_COLOR, 2, 16);
        }
    }
    for (int i = 0; i < PROJECTILE_COUNT; i++) {
        fake.projectiles[i] = fake_frame(FAKE_SPRITE_COLOR, 1, 8);
    }
    for (int i = 0; i < DIGIT_COUNT; i++) {
        fake.digits[i] = fake_frame((uint8_t)(FAKE_DIGIT_COLOR + i), 2, 16);
    }
    for (int s = 0; s < TILE_SET_COUNT; s++) {
        fake.tile_sets[s].tile_count = tile_counts[s];
        for (int t = 0; t < tile_counts[s]; t++) {
            fake.tile_sets[s].tiles[t].frame_count = 1;
            fake.tile_sets[s].tiles[t].frames[0] = fake_view((uint8_t)(FAKE_TILE_COLOR + t), TILE_SIZE, TILE_SIZE);
        }
    }
    for (int i = 0; i < PICTURE_COUNT; i++) {
        fake.pictures[i] = fake_view(FAKE_PICTURE_COLOR, PICTURE_W, PICTURE_H);
    }
    for (int i = 0; i < LEVEL_COUNT; i++) {
        fake.levels[i].width = 14;
    }
    return &fake;
}

#endif
