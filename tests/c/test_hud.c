#include "game/hud.h"

#include <stdlib.h>

#include "game/text.h"
#include "tests/c/check.h"
#include "tests/c/fake_assets.h"

enum { BACKGROUND = 9 };

static struct game g;

static void start(void)
{
    memset(&g, 0, sizeof g);
    g.assets = make_fake_assets();
    g.object_count = 1;
    g.objects[PLAYER].hp = FULL_ENERGY;
    render_init(&g.renderer);
    memset(g.renderer.pages, BACKGROUND, sizeof g.renderer.pages);
}

static uint8_t pixel(int page, int col, int y)
{
    return g.renderer.pages[page][y * SCREEN_W + col * COLUMN_W];
}

static void test_erase_leaves_draw_page(void)
{
    start();
    hud_add_item(&g, ITEM_RING, 0, 1);
    CHECK(g.item_flags[SLOT_RING]);
    CHECK(pixel(0, 29, 37) == FAKE_SPRITE_COLOR && pixel(1, 29, 37) == FAKE_SPRITE_COLOR);

    render_set_draw_page(&g.renderer, 1);
    hud_erase_item_on_page(&g, 0, 1, 0);
    CHECK(g.renderer.draw_page == 0 && g.item_flags[SLOT_RING]);
    CHECK(pixel(0, 29, 37) == 0 && pixel(0, 30, 52) == 0 && pixel(0, 31, 37) == BACKGROUND);
    CHECK(pixel(1, 29, 37) == FAKE_SPRITE_COLOR);

    hud_erase_item_on_page(&g, 0, 1, 1);
    CHECK(g.renderer.draw_page == 1 && !g.item_flags[SLOT_RING] && pixel(1, 29, 37) == 0);
}

static void test_items_are_masked(void)
{
    start();
    fake.sprites[16].frames[ITEM_KEY - 1].view = fake_view(COLOR_TRANSPARENT, 16, 16);
    hud_add_item(&g, ITEM_KEY, 1, 1);
    CHECK(pixel(0, 32, 37) == BACKGROUND && g.item_flags[SLOT_KEY]);
}

static void test_energy_bar_is_staggered(void)
{
    start();
    fake.sprites[5].frames[0] = fake_frame(FAKE_SPRITE_COLOR, 1, 16);
    g.objects[PLAYER].hp = 3;
    hud_refill_energy_bar(&g);
    CHECK(g.objects[PLAYER].hp == FULL_ENERGY && g.renderer.draw_page == 0);
    for (int page = 0; page < PAGE_COUNT; page++) {
        for (int i = 1; i <= FULL_ENERGY; i++) {
            int top = 118 + abs(page - i % 2);
            CHECK(pixel(page, 27 + i, top) == FAKE_SPRITE_COLOR);
            CHECK(pixel(page, 27 + i, top - 1) == BACKGROUND);
            CHECK(pixel(page, 27 + i, top + 15) == FAKE_SPRITE_COLOR);
            CHECK(pixel(page, 27 + i, top + 16) == BACKGROUND);
        }
    }
}

static void test_drain_energy(void)
{
    start();
    hud_drain_energy_bar(&g, 2);
    CHECK(g.objects[PLAYER].hp == 8);
    for (int page = 0; page < PAGE_COUNT; page++) {
        CHECK(pixel(page, 35, 117) == BACKGROUND && pixel(page, 36, 117) == 0);
        CHECK(pixel(page, 37, 136) == 0 && pixel(page, 37, 137) == BACKGROUND && pixel(page, 38, 117) == BACKGROUND);
    }
    p1_drain_energy(&g, 9);
    CHECK(g.objects[PLAYER].hp == 0 && pixel(0, 28, 117) == 0);
    p1_drain_energy(&g, 1);
    CHECK(g.objects[PLAYER].hp == 0);
}

static void test_lives(void)
{
    start();
    hud_set_lives(&g, 3);
    CHECK(g.lives == 3);
    CHECK(pixel(0, 28, 156) == FAKE_SPRITE_COLOR && pixel(1, 31, 156) == FAKE_SPRITE_COLOR);
    CHECK(pixel(0, 32, 156) == BACKGROUND);
    hud_lose_life(&g);
    CHECK(g.lives == 2);
    CHECK(pixel(0, 30, 156) == 0 && pixel(1, 31, 174) == 0 && pixel(0, 29, 156) == FAKE_SPRITE_COLOR);
    hud_lose_life(&g);
    hud_lose_life(&g);
    CHECK(g.lives == 0);
}

static void check_score_digits(int32_t score, const char *digits)
{
    g.score = score;
    hud_draw_score(&g);
    for (int i = 0; i < 5; i++) {
        for (int page = 0; page < PAGE_COUNT; page++) {
            CHECK(pixel(page, 28 + i * 2, 78) == FAKE_DIGIT_COLOR + digits[i] - '0');
        }
    }
    CHECK(pixel(0, 38, 78) == BACKGROUND);
}

static void test_score_digits(void)
{
    start();
    check_score_digits(0, "00000");
    check_score_digits(250, "00250");
    check_score_digits(123456, "12345");
}

static void test_text_glyphs(void)
{
    start();
    text_draw(&g, 1, 2, FONT_PLAIN, "\x80 7\x9A");
    CHECK(pixel(0, 4, 48) == FAKE_TILE_COLOR + 30);
    CHECK(pixel(0, 6, 48) == FAKE_TILE_COLOR);
    CHECK(pixel(0, 8, 48) == FAKE_DIGIT_COLOR + 7);
    CHECK(pixel(0, 10, 48) == FAKE_TILE_COLOR + 56);
    CHECK(pixel(0, 2, 48) == BACKGROUND && pixel(0, 12, 48) == BACKGROUND && pixel(0, 4, 64) == BACKGROUND);
    text_draw(&g, 0, 0, FONT_HIGHLIGHT, "\x9A\x9B\xFF");
    CHECK(pixel(0, 2, 16) == FAKE_TILE_COLOR + 84);
    CHECK(pixel(0, 4, 16) == FAKE_TILE_COLOR && pixel(0, 6, 16) == FAKE_TILE_COLOR);
}

int main(void)
{
    test_erase_leaves_draw_page();
    test_items_are_masked();
    test_energy_bar_is_staggered();
    test_drain_energy();
    test_lives();
    test_score_digits();
    test_text_glyphs();
    return check_result();
}
