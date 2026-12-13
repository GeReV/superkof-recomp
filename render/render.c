#include "render/render.h"

#include <assert.h>
#include <string.h>

enum { SCROLL_IN_ROWS = PLAYFIELD_H / SCROLL_IN_STEPS };

struct rect {
    int left, top, right, bottom; /* right and bottom are just outside */
};

static const struct rect screen_rect = {0, 0, SCREEN_W, SCREEN_H};
static const struct rect playfield_rect = {PLAYFIELD_X, PLAYFIELD_Y, PLAYFIELD_X + PLAYFIELD_W,
                                           PLAYFIELD_Y + PLAYFIELD_H};

static uint8_t *page_at(struct renderer *r, int page, int x, int y)
{
    return &r->pages[page][y * SCREEN_W + x];
}

static struct rect clip(int x, int y, int width, int height, const struct rect *limit)
{
    struct rect area;
    area.left = x > limit->left ? x : limit->left;
    area.top = y > limit->top ? y : limit->top;
    area.right = x + width < limit->right ? x + width : limit->right;
    area.bottom = y + height < limit->bottom ? y + height : limit->bottom;
    return area;
}

/* The one routine that copies image pixels; x, y are screen pixels and may lie outside the limit. */
static void blit(struct renderer *r, int x, int y, const struct image_view *view, enum draw_mode mode,
                 const struct rect *limit)
{
    struct rect area = clip(x, y, view->width, view->height, limit);
    for (int row = area.top; row < area.bottom; row++) {
        const uint8_t *from = view->pixels + (row - y) * view->stride;
        uint8_t *to = &r->pages[r->draw_page][row * SCREEN_W];
        for (int col = area.left; col < area.right; col++) {
            uint8_t color = from[col - x];
            if (color != COLOR_TRANSPARENT) {
                to[col] = color;
            } else if (mode == DRAW_OPAQUE) {
                to[col] = 0;
            }
        }
    }
}

void render_init(struct renderer *r)
{
    memset(r, 0, sizeof *r);
}

/* ega_SetDrawPage, EMONKEY 17ca:00ae */
void render_set_draw_page(struct renderer *r, uint8_t page)
{
    assert(page < PAGE_COUNT);
    r->draw_page = page;
}

/* ega_ShowPage, EMONKEY 17ca:00d9 */
void render_show_page(struct renderer *r, uint8_t page)
{
    assert(page < PAGE_COUNT);
    r->shown_page = page;
}

const uint8_t *render_shown_pixels(const struct renderer *r)
{
    return r->pages[r->shown_page];
}

/* ega_FillRect, EMONKEY 17ca:0628 */
void render_fill_columns(struct renderer *r, int col1, int y1, int col2, int y2, uint8_t color)
{
    render_fill_pixels(r, col1 * COLUMN_W, y1, col2 * COLUMN_W + COLUMN_W - 1, y2, color);
}

/* ega_FillRectPx, EMONKEY 17ca:0709 */
void render_fill_pixels(struct renderer *r, int x1, int y1, int x2, int y2, uint8_t color)
{
    struct rect area = clip(x1, y1, x2 - x1 + 1, y2 - y1 + 1, &screen_rect);
    if (area.left >= area.right) {
        return;
    }
    for (int y = area.top; y < area.bottom; y++) {
        memset(page_at(r, r->draw_page, area.left, y), color, (size_t)(area.right - area.left));
    }
}

/* ega_PutPlanes (opaque) and ega_PutPlanesMasked (masked), EMONKEY 17ca:013d and 17ca:0285 */
void render_image(struct renderer *r, int col, int y, const struct image_view *view, enum draw_mode mode)
{
    blit(r, col * COLUMN_W, y, view, mode, &screen_rect);
}

void render_picture(struct renderer *r, const struct image_view *view)
{
    blit(r, PLAYFIELD_X, PLAYFIELD_Y, view, DRAW_OPAQUE, &playfield_rect);
}

void render_sprite_at(struct renderer *r, const struct sprite_frame *frame, int x, int y)
{
    blit(r, PLAYFIELD_X + x + frame->draw_dx, PLAYFIELD_Y + y + frame->draw_dy, &frame->view, DRAW_MASKED,
         &playfield_rect);
}

/* spr_DrawClipped, EMONKEY 1000:0000 */
void render_sprite(struct renderer *r, const struct sprite_frame *frame, int x, int y, int scroll_x)
{
    render_sprite_at(r, frame, (x - scroll_x) * COLUMN_W, y);
}

void render_playfield_at(struct renderer *r, const struct tile_set *set, const struct level_map *map, int scroll_x,
                         unsigned frame_counter)
{
    assert(scroll_x >= 0 && scroll_x <= (map->width - MIN_MAP_COLS) * TILE_SIZE);
    int first_col = scroll_x / TILE_SIZE;
    int hidden = scroll_x % TILE_SIZE;
    int cols = MIN_MAP_COLS + (hidden > 0 ? 1 : 0);
    for (int col = 0; col < cols; col++) {
        for (int row = 0; row < MAP_ROWS; row++) {
            const struct tile *tile = &set->tiles[map->tiles[first_col + col][row]];
            blit(r, PLAYFIELD_X - hidden + col * TILE_SIZE, PLAYFIELD_Y + row * TILE_SIZE,
                 &tile->frames[frame_counter % tile->frame_count], DRAW_OPAQUE, &playfield_rect);
        }
    }
}

/* map_DrawPlayfield, EMONKEY 1000:133f. The original draws the half tiles at an odd scroll's edges with routines of
 * their own; here the playfield's clipping does it. */
void render_playfield(struct renderer *r, const struct tile_set *set, const struct level_map *map, int scroll_x,
                      unsigned frame_counter)
{
    render_playfield_at(r, set, map, scroll_x * COLUMN_W, frame_counter);
}

/* One pass of the outer loop of vid_ScrollInPlayfield, EMONKEY 1000:087b */
void render_scroll_in_step(struct renderer *r, int step)
{
    assert(step >= 0 && step < SCROLL_IN_STEPS);
    for (int y = PLAYFIELD_H - 1; y >= SCROLL_IN_ROWS; y--) {
        memcpy(page_at(r, 0, PLAYFIELD_X, PLAYFIELD_Y + y),
               page_at(r, 0, PLAYFIELD_X, PLAYFIELD_Y + y - SCROLL_IN_ROWS), PLAYFIELD_W);
    }
    int source = PLAYFIELD_H - SCROLL_IN_ROWS * (step + 1);
    for (int y = 0; y < SCROLL_IN_ROWS; y++) {
        memcpy(page_at(r, 0, PLAYFIELD_X, PLAYFIELD_Y + y), page_at(r, 1, PLAYFIELD_X, PLAYFIELD_Y + source + y),
               PLAYFIELD_W);
    }
}
