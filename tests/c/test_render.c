#include <assert.h>
#include <stdlib.h>

#include "game/hud.h"
#include "render/render.h"
#include "tests/c/check.h"

enum {
    T = COLOR_TRANSPARENT
};

static renderer_t r;

static int at(int page, int x, int y)
{
    return r.pages[page][y * SCREEN_W + x];
}

static void fill_page(int page, uint8_t color)
{
    memset(r.pages[page], color, (size_t)SCREEN_W * SCREEN_H);
}

static void start(uint8_t color)
{
    render_init(&r);
    fill_page(0, color);
}

static bool page_is(int page, uint8_t color)
{
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        if (r.pages[page][i] != color) {
            return false;
        }
    }
    return true;
}

static sprite_frame_t solid_frame(uint8_t *pixels, int width, int height, uint8_t color)
{
    sprite_frame_t frame;
    memset(&frame, 0, sizeof frame);
    memset(pixels, color, (size_t)width * (size_t)height);
    frame.view.pixels = pixels;
    frame.view.stride = width;
    frame.view.width = width;
    frame.view.height = height;
    return frame;
}

static void test_init(void)
{
    memset(&r, 9, sizeof r);
    render_init(&r);
    CHECK(page_is(0, 0) && page_is(1, 0));
    CHECK(r.draw_page == 0 && r.shown_page == 0);
    render_show_page(&r, 1);
    CHECK(render_shown_pixels(&r) == r.pages[1]);
}

static void test_fill_edges_inclusive(void)
{
    start(0);
    render_fill_pixels(&r, 14, 14, 209, 177, 8);
    CHECK(at(0, 14, 14) == 8 && at(0, 209, 177) == 8 && at(0, 100, 100) == 8);
    CHECK(at(0, 13, 14) == 0 && at(0, 210, 177) == 0 && at(0, 14, 13) == 0 && at(0, 209, 178) == 0);
}

static void test_fill_columns(void)
{
    start(0);
    render_fill_columns(&r, 28, 156, 37, 174, 5);
    CHECK(at(0, 224, 156) == 5 && at(0, 303, 174) == 5);
    CHECK(at(0, 223, 156) == 0 && at(0, 304, 174) == 0 && at(0, 224, 155) == 0 && at(0, 303, 175) == 0);
}

static void test_fill_clips_to_page(void)
{
    start(0);
    render_fill_pixels(&r, -50, -50, 1000, 1000, 3);
    CHECK(page_is(0, 3) && page_is(1, 0));
}

static void test_image_modes(void)
{
    uint8_t pixels[4] = {T, 2, 3, T};
    image_view_t view = {NULL, 2, 2, 2};
    view.pixels = pixels;
    start(7);
    render_image(&r, 1, 5, &view, DRAW_MASKED);
    CHECK(at(0, 8, 5) == 7 && at(0, 9, 5) == 2 && at(0, 8, 6) == 3 && at(0, 9, 6) == 7);
    render_image(&r, 2, 5, &view, DRAW_OPAQUE);
    CHECK(at(0, 16, 5) == 0 && at(0, 17, 5) == 2 && at(0, 16, 6) == 3 && at(0, 17, 6) == 0);
    CHECK(at(0, 18, 5) == 7 && at(0, 16, 7) == 7);
}

static void test_image_clips_to_page(void)
{
    uint8_t pixels[16 * 16];
    sprite_frame_t frame = solid_frame(pixels, 16, 16, 4);
    start(7);
    render_image(&r, 39, 192, &frame.view, DRAW_OPAQUE); /* half outside to the right and below */
    render_image(&r, -1, -8, &frame.view, DRAW_OPAQUE);
    CHECK(at(0, 319, 199) == 4 && at(0, 0, 192) == 7);
    CHECK(at(0, 7, 7) == 4 && at(0, 8, 7) == 7 && at(0, 7, 8) == 7);
    CHECK(page_is(1, 0));
}

static void test_sprite_position(void)
{
    uint8_t pixels[16 * 16];
    sprite_frame_t frame = solid_frame(pixels, 16, 16, 4);
    start(0);
    render_sprite(&r, &frame, 3, 10, 1);
    CHECK(at(0, 32, 26) == 4 && at(0, 47, 41) == 4);
    CHECK(at(0, 31, 26) == 0 && at(0, 48, 41) == 0 && at(0, 32, 25) == 0 && at(0, 47, 42) == 0);

    start(0);
    frame.draw_dx = -3;
    frame.draw_dy = 2;
    render_sprite(&r, &frame, 3, 10, 1);
    CHECK(at(0, 29, 28) == 4 && at(0, 28, 28) == 0 && at(0, 29, 27) == 0);
}

static void test_sprite_is_masked(void)
{
    uint8_t pixels[2] = {T, 6};
    sprite_frame_t frame = solid_frame(pixels, 2, 1, 6);
    pixels[0] = T;
    start(7);
    render_sprite(&r, &frame, 0, 0, 0);
    CHECK(at(0, 16, 16) == 7 && at(0, 17, 16) == 6);
}

static void test_sprite_clips_to_playfield(void)
{
    static const int places[][2] = {{-1, 50}, {23, 50}, {10, -8}, {10, 152}, {-1, -8}, {23, 152}};
    uint8_t pixels[16 * 16];
    sprite_frame_t frame = solid_frame(pixels, 16, 16, 4);
    for (size_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        int inside = 0, outside = 0;
        start(0);
        render_sprite(&r, &frame, places[i][0], places[i][1], 0);
        for (int y = 0; y < SCREEN_H; y++) {
            for (int x = 0; x < SCREEN_W; x++) {
                bool in_playfield = x >= 16 && x <= 207 && y >= 16 && y <= 175;
                if (at(0, x, y) != 0) {
                    *(in_playfield ? &inside : &outside) += 1;
                }
            }
        }
        CHECK(outside == 0);
        CHECK(inside == (i < 4 ? 8 * 16 : 8 * 8));
    }
}

static void test_sprite_fully_outside(void)
{
    static const int places[][2] = {{-100, 50}, {100, 50}, {10, -100}, {10, 300},
                                    {-2, 50},   {24, 50},  {10, -16},  {10, 160}};
    uint8_t pixels[16 * 16];
    sprite_frame_t frame = solid_frame(pixels, 16, 16, 4);
    start(0);
    for (size_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        render_sprite(&r, &frame, places[i][0], places[i][1], 0);
    }
    CHECK(page_is(0, 0));
}

/* A 14-column map whose tile n is in column n. Tile n has n % 3 + 1 frames; its left half is colour n * 8 + frame,
 * its right half that plus 4. */
static tile_set_t set;
static level_map_t map;
static uint8_t tile_pixels[14][3][TILE_SIZE * TILE_SIZE];

static void make_level(void)
{
    memset(&set, 0, sizeof set);
    memset(&map, 0, sizeof map);
    set.tile_count = 14;
    map.width = 14;
    for (int n = 0; n < 14; n++) {
        set.tiles[n].frame_count = (uint8_t)(n % 3 + 1);
        for (int f = 0; f < 3; f++) {
            for (int i = 0; i < TILE_SIZE * TILE_SIZE; i++) {
                tile_pixels[n][f][i] = (uint8_t)(n * 8 + f + (i % TILE_SIZE >= 8 ? 4 : 0));
            }
            set.tiles[n].frames[f].pixels = tile_pixels[n][f];
            set.tiles[n].frames[f].stride = TILE_SIZE;
            set.tiles[n].frames[f].width = TILE_SIZE;
            set.tiles[n].frames[f].height = TILE_SIZE;
        }
        for (int row = 0; row < MAP_ROWS; row++) {
            map.tiles[n][row] = (uint8_t)n;
        }
    }
}

static void test_playfield_even_scroll(void)
{
    make_level();
    start(255);
    render_playfield(&r, &set, &map, 4, 0); /* the maximum: columns 2..13 */
    CHECK(at(0, 16, 16) == 16 && at(0, 24, 16) == 20 && at(0, 32, 16) == 24);
    CHECK(at(0, 207, 175) == 13 * 8 + 4);
    CHECK(at(0, 15, 16) == 255 && at(0, 208, 16) == 255 && at(0, 16, 15) == 255 && at(0, 16, 176) == 255);
}

static void test_playfield_odd_scroll(void)
{
    make_level();
    start(255);
    render_playfield(&r, &set, &map, 1, 0);
    CHECK(at(0, 16, 16) == 4);       /* the right half of map column 0 */
    CHECK(at(0, 24, 16) == 8);       /* then column 1 */
    CHECK(at(0, 207, 175) == 12 * 8); /* the left half of column 12 */
    CHECK(at(0, 15, 100) == 255 && at(0, 208, 100) == 255);
}

static void test_tile_animation(void)
{
    make_level();
    start(255);
    render_playfield(&r, &set, &map, 0, 4);
    CHECK(at(0, 16, 16) == 0);          /* tile 0 has one frame */
    CHECK(at(0, 32, 16) == 8);          /* tile 1 has two: 4 % 2 = 0 */
    CHECK(at(0, 48, 16) == 2 * 8 + 1);  /* tile 2 has three: 4 % 3 = 1 */
}

static void test_picture(void)
{
    static uint8_t pixels[PICTURE_W * PICTURE_H];
    sprite_frame_t frame = solid_frame(pixels, PICTURE_W, PICTURE_H, 9);
    pixels[0] = T;
    start(7);
    render_picture(&r, &frame.view);
    CHECK(at(0, 16, 16) == 0 && at(0, 17, 16) == 9 && at(0, 207, 175) == 9);
    CHECK(at(0, 15, 16) == 7 && at(0, 208, 175) == 7 && at(0, 207, 176) == 7);
}

static void test_scroll_in(void)
{
    render_init(&r);
    for (int y = 0; y < SCREEN_H; y++) {
        memset(&r.pages[0][(size_t)y * SCREEN_W], 200 - y / 2, SCREEN_W);
        memset(&r.pages[1][(size_t)y * SCREEN_W], y, SCREEN_W);
    }
    render_set_draw_page(&r, 1);
    render_scroll_in_step(&r, 0);
    CHECK(at(0, 16, 16) == 168 && at(0, 207, 23) == 175); /* page 1's last 8 playfield rows arrive at the top */
    CHECK(at(0, 16, 24) == 200 - 16 / 2);                 /* and page 0's old rows moved down by 8 */
    CHECK(at(0, 16, 175) == 200 - 167 / 2);

    for (int step = 1; step < SCROLL_IN_STEPS; step++) {
        render_scroll_in_step(&r, step);
    }
    for (int y = 16; y < 176; y++) {
        CHECK(at(0, 16, y) == y && at(0, 207, y) == y);
    }
    CHECK(at(0, 15, 100) == 150 && at(0, 208, 100) == 150 && at(0, 16, 15) == 193 && at(0, 16, 176) == 112);
    CHECK(at(1, 16, 16) == 16);
}

static void test_draws_only_on_draw_page(void)
{
    uint8_t pixels[16 * 16];
    sprite_frame_t frame = solid_frame(pixels, 16, 16, 4);
    make_level();
    start(0);
    render_set_draw_page(&r, 1);
    render_fill_pixels(&r, 0, 0, 319, 199, 1);
    render_playfield(&r, &set, &map, 0, 0);
    render_sprite(&r, &frame, 3, 3, 0);
    render_image(&r, 0, 0, &frame.view, DRAW_OPAQUE);
    CHECK(page_is(0, 0));
    CHECK(at(1, 0, 0) == 4 && at(1, 319, 199) == 1);
}

static void test_screen_layout(void)
{
    render_init(&r);
    hud_draw_screen_layout(&r);
    for (int page = 0; page < PAGE_COUNT; page++) {
        CHECK(at(page, 0, 0) == 7 && at(page, 319, 199) == 7);
        CHECK(at(page, 14, 14) == 8 && at(page, 209, 177) == 8 && at(page, 210, 177) == 7);
        CHECK(at(page, 224, 156) == 0 && at(page, 303, 174) == 0 && at(page, 222, 154) == 8);
        CHECK(at(page, 224, 117) == 0 && at(page, 224, 76) == 0 && at(page, 224, 16) == 0);
        CHECK(at(page, 305, 58) == 8 && at(page, 306, 58) == 7);
    }
    CHECK(r.draw_page == 1 && r.shown_page == 0);
}

/* The renderer guards its page numbers and scroll range with assert, so every build must keep it. */
static void test_asserts_are_on(void)
{
    bool on = false;
    assert((on = true)); /* NOLINT(bugprone-assert-side-effect): the side effect shows that assert runs */
    CHECK(on);
}

int main(void)
{
    test_asserts_are_on();
    test_init();
    test_fill_edges_inclusive();
    test_fill_columns();
    test_fill_clips_to_page();
    test_image_modes();
    test_image_clips_to_page();
    test_sprite_position();
    test_sprite_is_masked();
    test_sprite_clips_to_playfield();
    test_sprite_fully_outside();
    test_playfield_even_scroll();
    test_playfield_odd_scroll();
    test_tile_animation();
    test_picture();
    test_scroll_in();
    test_draws_only_on_draw_page();
    test_screen_layout();
    return check_result();
}
