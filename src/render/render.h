/* render.h: the shared software renderer. Draws at once into two 320x200 pages of colour numbers.
 *
 * Two pages are part of the game, not a convenience: some effects are drawn on one page only and blink as the pages
 * alternate. Positions use the original's units: x in 8-pixel columns, y in pixels, unless a name says pixels. */
#ifndef SUPERKOF_RENDER_RENDER_H
#define SUPERKOF_RENDER_RENDER_H

#include <stdint.h>

#include "render/assets.h"

enum {
    SCREEN_W = 320,
    SCREEN_H = 200,
    COLUMN_W = 8,
    PAGE_COUNT = 2,
    COMPOSED_PAGE = 2, /* no page of the game: scene.c draws the pictures between updates here */
    PLAYFIELD_X = 16,
    PLAYFIELD_Y = 16,
    PLAYFIELD_W = 192,
    PLAYFIELD_H = 160,
    PLAYFIELD_COLS = 24,
    SCROLL_IN_STEPS = 20
};

typedef enum draw_mode {
    DRAW_MASKED, /* transparent pixels leave the page as it is */
    DRAW_OPAQUE  /* transparent pixels are painted as colour 0 */
} draw_mode_t;

typedef struct renderer {
    uint8_t pages[PAGE_COUNT + 1][SCREEN_W * SCREEN_H];
    uint8_t draw_page, shown_page;
} renderer_t;

void render_init(renderer_t *r);
void render_set_draw_page(renderer_t *r, uint8_t page);
void render_show_page(renderer_t *r, uint8_t page);
const uint8_t *render_shown_pixels(const renderer_t *r);

/* Filled rectangles; both corners are included. */
void render_fill_columns(renderer_t *r, int col1, int y1, int col2, int y2, uint8_t color);
void render_fill_pixels(renderer_t *r, int x1, int y1, int x2, int y2, uint8_t color);

/* Draws an image anywhere on the page. */
void render_image(renderer_t *r, int col, int y, const image_view_t *view, draw_mode_t mode);

/* Fills the playfield with a full-size picture. */
void render_picture(renderer_t *r, const image_view_t *view);

/* Draws a sprite at level position x, y, clipped to the playfield. */
void render_sprite(renderer_t *r, const sprite_frame_t *frame, int x, int y, int scroll_x);

/* Draws the level's tiles. scroll_x is in columns, 0 to (map width - 12) * 2; tiles are two columns wide. */
void render_playfield(renderer_t *r,
                      const tile_set_t *set,
                      const level_map_t *map,
                      int scroll_x,
                      unsigned frame_counter);

/* The same two in pixels: x and y from the playfield's corner, scroll_x from the level's left end. */
void render_sprite_at(renderer_t *r, const sprite_frame_t *frame, int x, int y);
void render_playfield_at(renderer_t *r,
                         const tile_set_t *set,
                         const level_map_t *map,
                         int scroll_x,
                         unsigned frame_counter);

/* One step (0 to SCROLL_IN_STEPS - 1) of sliding page 1's playfield down over page 0's, whatever pages are current. */
void render_scroll_in_step(renderer_t *r, int step);

#endif
