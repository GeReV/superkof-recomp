#include "render/scene.h"
#include "tests/c/check.h"

enum { SPRITE_COLOR = 100, OTHER_COLOR = 101, HALF = SLIDE_END / 2, Y = 40 };

static struct renderer renderer;
static struct scene_recorder recorder;
static struct tile_set set;
static struct level_map map;
static struct sprite_frame frame, other_frame;
static uint8_t tile_pixels[TILE_SIZE * TILE_SIZE], sprite_pixels[64], other_pixels[64];

/* Every tile counts its columns from 0 to 15, so a picture shows where the camera is. */
static void start(void)
{
    render_init(&renderer);
    memset(&recorder, 0xAA, sizeof recorder);
    scene_reset(&recorder);
    memset(&set, 0, sizeof set);
    memset(&map, 0, sizeof map);
    map.width = 30;
    for (int i = 0; i < TILE_SIZE * TILE_SIZE; i++) {
        tile_pixels[i] = (uint8_t)(i % TILE_SIZE);
    }
    const struct image_view tile_view = {tile_pixels, TILE_SIZE, TILE_SIZE, TILE_SIZE};
    set.tile_count = 1;
    set.tiles[0].frame_count = 1;
    set.tiles[0].frames[0] = tile_view;

    const struct image_view sprite_view = {sprite_pixels, 8, 8, 8};
    const struct image_view other_view = {other_pixels, 8, 8, 8};
    memset(sprite_pixels, SPRITE_COLOR, sizeof sprite_pixels);
    memset(other_pixels, OTHER_COLOR, sizeof other_pixels);
    memset(&frame, 0, sizeof frame);
    frame.view = sprite_view;
    other_frame = frame;
    other_frame.view = other_view;
}

static void begin(int scroll_col)
{
    scene_begin(&recorder, &set, &map, scroll_col, 0);
}

static void add(uint32_t id, const struct sprite_frame *picture, int x, int y, int offset_x)
{
    struct scene_sprite sprite = {0};
    sprite.id = id;
    sprite.frame = picture;
    sprite.x = x;
    sprite.y = y;
    sprite.offset_x = (int16_t)offset_x;
    scene_add(&recorder, &sprite);
}

static void one_sprite_scene(uint32_t id, int x, int offset_x)
{
    begin(0);
    add(id, &frame, x, Y, offset_x);
    scene_end(&recorder);
}

static const uint8_t *compose(int progress)
{
    return scene_compose(&recorder, &renderer, progress);
}

/* The first playfield column, in pixels, with this colour; -1 if there is none. */
static int find(int progress, uint8_t color)
{
    const uint8_t *row = compose(progress) + (PLAYFIELD_Y + Y) * SCREEN_W + PLAYFIELD_X;
    for (int x = 0; x < PLAYFIELD_W; x++) {
        if (row[x] == color) {
            return x;
        }
    }
    return -1;
}

static int camera(int progress)
{
    return compose(progress)[PLAYFIELD_Y * SCREEN_W + PLAYFIELD_X];
}

static void test_camera_slides(void)
{
    start();
    begin(2);
    scene_end(&recorder);
    begin(3);
    scene_end(&recorder);
    CHECK(camera(0) == 0 && camera(HALF) == 4 && camera(SLIDE_END) == 8); /* 16, 20 and 24, modulo 16 */
}

static void test_camera_jump_is_a_cut(void)
{
    start();
    map.width = 60;
    begin(0);
    scene_end(&recorder);
    begin(MAX_SLIDE_PIXELS / COLUMN_W + 1);
    add(5, &frame, 80, Y, 0);
    scene_end(&recorder);
    CHECK(camera(0) == camera(SLIDE_END) && find(0, SPRITE_COLOR) == find(SLIDE_END, SPRITE_COLOR));
}

static void test_sprite_slides_both_ways(void)
{
    start();
    one_sprite_scene(5, 40, 0);
    one_sprite_scene(5, 48, 0);
    CHECK(find(0, SPRITE_COLOR) == 40 && find(HALF, SPRITE_COLOR) == 44 && find(SLIDE_END, SPRITE_COLOR) == 48);
    one_sprite_scene(5, 40, 0);
    CHECK(find(0, SPRITE_COLOR) == 48 && find(HALF, SPRITE_COLOR) == 44 && find(SLIDE_END, SPRITE_COLOR) == 40);
}

static void test_sprite_stays_with_the_camera(void)
{
    start();
    begin(2);
    add(5, &frame, 80, Y, 0);
    scene_end(&recorder);
    begin(3);
    add(5, &frame, 88, Y, 0);
    scene_end(&recorder);
    for (int progress = 0; progress <= SLIDE_END; progress++) {
        CHECK(find(progress, SPRITE_COLOR) == 64);
    }
}

static void test_what_snaps(void)
{
    start();
    one_sprite_scene(0, 40, 0);
    one_sprite_scene(0, 48, 0);
    CHECK(find(0, SPRITE_COLOR) == 48); /* no identity */
    one_sprite_scene(6, 56, 0);
    CHECK(find(0, SPRITE_COLOR) == 56); /* new */
    one_sprite_scene(6, 56 + MAX_SLIDE_PIXELS, 0);
    CHECK(find(0, SPRITE_COLOR) == 56);
    one_sprite_scene(6, 56 - 1, 0);
    CHECK(find(0, SPRITE_COLOR) == 55); /* too far */
}

static void test_offset_does_not_slide(void)
{
    start();
    one_sprite_scene(5, 40, 0);
    one_sprite_scene(5, 48, -16);
    CHECK(find(0, SPRITE_COLOR) == 24 && find(SLIDE_END, SPRITE_COLOR) == 32);
}

static void test_identity_not_order(void)
{
    start();
    begin(0);
    add(5, &frame, 40, Y, 0);
    add(6, &other_frame, 52, Y, 0);
    scene_end(&recorder);
    begin(0);
    add(6, &other_frame, 44, Y, 0);
    add(5, &frame, 40, Y, 0);
    scene_end(&recorder);
    CHECK(find(0, SPRITE_COLOR) == 40 && find(0, OTHER_COLOR) == 52);
    CHECK(find(SLIDE_END, SPRITE_COLOR) == 40 && find(SLIDE_END, OTHER_COLOR) == 48); /* 5 is now on top */
}

static void test_reset(void)
{
    start();
    CHECK(compose(HALF) == render_shown_pixels(&renderer));
    CHECK(scene_count(&recorder) == 0);
    one_sprite_scene(5, 40, 0);
    CHECK(scene_count(&recorder) == 1);
    CHECK(find(0, SPRITE_COLOR) == 40 && find(SLIDE_END, SPRITE_COLOR) == 40);
    one_sprite_scene(5, 48, 0);
    CHECK(scene_count(&recorder) == 2);
    scene_reset(&recorder);
    CHECK(compose(HALF) == render_shown_pixels(&renderer));
    one_sprite_scene(5, 56, 0);
    CHECK(find(0, SPRITE_COLOR) == 56);

    begin(0);
    add(5, &frame, 64, Y, 0);
    scene_reset(&recorder); /* a pause in the middle of an update */
    scene_end(&recorder);
    CHECK(scene_count(&recorder) == 1);
    CHECK(find(0, SPRITE_COLOR) == 64);
}

static void test_unfinished_scene_is_dropped(void)
{
    start();
    one_sprite_scene(5, 40, 0);
    begin(1);
    add(5, &frame, 46, Y, 0);
    CHECK(scene_count(&recorder) == 1 && find(SLIDE_END, SPRITE_COLOR) == 40);
    one_sprite_scene(5, 48, 0);
    CHECK(find(0, SPRITE_COLOR) == 40 && find(SLIDE_END, SPRITE_COLOR) == 48);
}

static void test_full_scene(void)
{
    start();
    begin(0);
    for (int i = 0; i < MAX_SCENE_SPRITES; i++) {
        add(5, &frame, 0, Y, 0);
    }
    add(6, &other_frame, 40, Y, 0);
    scene_end(&recorder);
    CHECK(find(SLIDE_END, OTHER_COLOR) == -1 && find(SLIDE_END, SPRITE_COLOR) == 0);
}

static void test_rest_of_the_screen(void)
{
    start();
    memset(renderer.pages[1], 77, SCREEN_W * SCREEN_H);
    render_show_page(&renderer, 1);
    one_sprite_scene(5, 40, 0);
    one_sprite_scene(5, 48, 0);
    const uint8_t *pixels = compose(HALF);
    int wrong = 0;
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        int x = i % SCREEN_W - PLAYFIELD_X;
        int y = i / SCREEN_W - PLAYFIELD_Y;
        bool inside = x >= 0 && x < PLAYFIELD_W && y >= 0 && y < PLAYFIELD_H;
        wrong += inside == (pixels[i] == 77);
    }
    CHECK(wrong == 0);
    CHECK(renderer.draw_page == 0 && renderer.shown_page == 1);
    CHECK(renderer.pages[0][0] == 0 && renderer.pages[1][PLAYFIELD_Y * SCREEN_W + PLAYFIELD_X] == 77);
}

/* The map may change after it was drawn. */
static void test_scene_keeps_the_map(void)
{
    start();
    set.tile_count = 2;
    set.tiles[1] = set.tiles[0];
    set.tiles[1].frames[0].pixels = other_pixels;
    set.tiles[1].frames[0].stride = 0; /* any row will do */
    set.tiles[1].frames[0].width = 8;
    one_sprite_scene(5, 40, 0);
    map.tiles[0][0] = 1;
    CHECK(camera(SLIDE_END) == 0);
}

int main(void)
{
    test_camera_slides();
    test_camera_jump_is_a_cut();
    test_sprite_slides_both_ways();
    test_sprite_stays_with_the_camera();
    test_what_snaps();
    test_offset_does_not_slide();
    test_identity_not_order();
    test_reset();
    test_unfinished_scene_is_dropped();
    test_full_scene();
    test_rest_of_the_screen();
    test_scene_keeps_the_map();
    return check_result();
}
