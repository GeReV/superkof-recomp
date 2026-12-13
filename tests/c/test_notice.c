/* The sign that names the mode. */
#include "game/notice.h"

#include "game/motion.h"
#include "game/wait.h"
#include "host/headless/host_headless.h"
#include "tests/c/check.h"
#include "tests/c/fake_assets.h"

enum { WHITE = 15 };

static struct game g;

static void start(void)
{
    memset(&g, 0, sizeof g);
    g.assets = make_fake_assets();
    render_init(&g.renderer);
    g.smooth = g.quick.on = true;
    pacer_start(&g.motion.pacer, DEFAULT_FPS, 0, host_time_ms());
    headless_set_time_limit(host_time_ms() + 600000);
}

/* How many pixels of the last picture are the sign's letters. The fake room has nothing white. */
static int white_pixels(void)
{
    int count = 0;
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        count += headless_last_pixels()[i] == WHITE;
    }
    return count;
}

static void press(uint8_t key)
{
    headless_push(HOST_EVENT_KEY_DOWN, key, 0);
    headless_push(HOST_EVENT_KEY_UP, key, 0);
}

static void test_time_and_pages(void)
{
    static struct renderer before;

    start();
    before = g.renderer;
    wait_ms(&g, 60);
    CHECK(white_pixels() == 0);
    notice_show(&g, "ORIGINAL");
    wait_ms(&g, NOTICE_MS - 100);
    CHECK(white_pixels() > 100);
    CHECK(memcmp(&before, &g.renderer, sizeof before) == 0);
    wait_ms(&g, 300);
    CHECK(white_pixels() == 0);
}

static void test_keys(void)
{
    static const struct {
        uint8_t key;
        const char *text;
    } presses[] = {
        {SCAN_F6, "60 FPS"},       {SCAN_F6, "30 FPS"},        {SCAN_F7, "FAST MOVES OFF"}, {SCAN_F7, "FAST MOVES ON"},
        {SCAN_F8, "SMOOTH OFF"},   {SCAN_F8, "SMOOTH ON"},     {SCAN_F9, "ORIGINAL"},       {SCAN_F6, "ORIGINAL"},
        {SCAN_F7, "ORIGINAL"},     {SCAN_F8, "ORIGINAL"},      {SCAN_F9, "IMPROVED"},
    };
    start();
    for (size_t i = 0; i < sizeof presses / sizeof presses[0]; i++) {
        press(presses[i].key);
        wait_ms(&g, 100);
        CHECK(strcmp(g.notice.text, presses[i].text) == 0);
        CHECK(white_pixels() > 100);
    }
    CHECK(g.smooth && g.quick.on && !g.original && g.motion.pacer.fps == DEFAULT_FPS);
}

static void press_a_key_later(struct game *game, void *context)
{
    (void)game;
    (void)context;
    headless_push(HOST_EVENT_KEY_DOWN, SCAN_M, NOTICE_MS + 200);
}

static void test_while_a_picture_waits(void)
{
    start();
    g.hooks.before_key_wait = press_a_key_later;
    notice_show(&g, "IMPROVED");
    wait_key(&g);
    CHECK(white_pixels() == 0);
}

/* The sign stays inside the playfield, with its edge, and every letter of every text exists. */
static void test_texts_fit(void)
{
    static const char *const texts[] = {"ORIGINAL", "IMPROVED", "FAST MOVES ON", "FAST MOVES OFF",
                                        "SMOOTH ON", "SMOOTH OFF", "30 FPS", "60 FPS"};
    static uint8_t pixels[SCREEN_W * SCREEN_H];

    start();
    for (size_t i = 0; i < sizeof texts / sizeof texts[0]; i++) {
        int letters = 0;
        for (const char *c = texts[i]; *c != '\0'; c++) {
            letters += *c != ' ';
        }
        memset(pixels, 7, sizeof pixels);
        notice_show(&g, texts[i]);
        notice_draw(&g, pixels);
        bool white_before = false;
        int strokes = 0; /* groups of columns with white in them: one for each letter */
        for (int x = 0; x < SCREEN_W; x++) {
            bool white = false;
            for (int y = 0; y < SCREEN_H; y++) {
                uint8_t pixel = pixels[y * SCREEN_W + x];
                white = white || pixel == WHITE;
                CHECK(pixel == 7 || (x >= PLAYFIELD_X && x < PLAYFIELD_X + PLAYFIELD_W));
            }
            strokes += white && !white_before;
            white_before = white;
        }
        CHECK(strokes == letters);
    }
}

int main(void)
{
    test_time_and_pages();
    test_keys();
    test_while_a_picture_waits();
    test_texts_fit();
    return check_result();
}
