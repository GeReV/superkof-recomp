/* Run without arguments. The tests run this program again, as "test_wait quit-update" and so on. */
#include "game/wait.h"

#include <stdlib.h>

#include "host/headless/host_headless.h"
#include "tests/c/check.h"
#include "tests/c/fake_assets.h"

static struct game g;

static void start(void)
{
    memset(&g, 0, sizeof g);
    g.assets = make_fake_assets();
    render_init(&g.renderer);
    headless_set_time_limit(host_time_ms() + 600000);
}

static void test_update_pace(void)
{
    start();
    wait_update(&g, PLACE_ROOM);
    uint32_t begin = host_time_ms();
    for (int i = 0; i < 91; i++) {
        CHECK(!wait_update(&g, PLACE_ROOM));
    }
    uint32_t took = host_time_ms() - begin;
    CHECK(took > 9880 && took < 10120);
}

static void test_no_burst_after_a_long_stop(void)
{
    start();
    wait_update(&g, PLACE_ROOM);
    headless_advance(60000);
    wait_update(&g, PLACE_ROOM);
    uint32_t first = host_time_ms();
    wait_update(&g, PLACE_ROOM);
    uint32_t second = host_time_ms();
    wait_update(&g, PLACE_ROOM);
    CHECK(second - first >= 50 && host_time_ms() - second >= 50);
}

/* The original compares the low bytes of the tick counter. */
static void test_pace_wraps(void)
{
    start();
    uint32_t wrap = 256u * 65536u / 1193u + 1; /* milliseconds in 256 ticks, about */
    headless_advance(wrap - host_time_ms() % wrap);
    wait_update(&g, PLACE_ROOM);
    g.last_tick = 255;
    uint32_t before = host_time_ms();
    wait_update(&g, PLACE_ROOM);
    CHECK(host_time_ms() == before && g.last_tick < 4);
}

static int presses(unsigned ms)
{
    int count = 0;
    wait_ms(&g, ms);
    while (keys_pending(&g.keys)) {
        keys_take(&g.keys);
        count++;
    }
    return count;
}

static void test_key_repeat(void)
{
    start();
    g.key_repeat = true;
    headless_push(HOST_EVENT_KEY_DOWN, SCAN_SPACE, 0);
    CHECK(presses(490) == 1);
    g.keys.down[SCAN_SPACE] = false; /* the game does this after a shot */
    CHECK(presses(20) == 1 && g.keys.down[SCAN_SPACE]);
    CHECK(presses(910) == 10);

    headless_push(HOST_EVENT_KEY_DOWN, SCAN_LEFT, 0);
    CHECK(presses(490) == 1);
    CHECK(presses(20) == 1 && g.keys.down[SCAN_SPACE]);
    headless_push(HOST_EVENT_KEY_UP, SCAN_SPACE, 0); /* not the repeating key */
    CHECK(presses(91) == 1);
    headless_push(HOST_EVENT_KEY_UP, SCAN_LEFT, 0);
    CHECK(presses(2000) == 0 && !g.keys.down[SCAN_LEFT]);

    headless_push(HOST_EVENT_KEY_DOWN, SCAN_SPACE, 0);
    presses(0);
    headless_advance(60000);
    CHECK(presses(0) == 1); /* no burst after a long stop either */
    CHECK(presses(80) == 0);
    headless_push(HOST_EVENT_KEY_UP, SCAN_SPACE, 0);
    presses(0);
}

static void test_no_key_repeat_when_off(void)
{
    start();
    headless_push(HOST_EVENT_KEY_DOWN, SCAN_SPACE, 0);
    CHECK(presses(3000) == 1);
}

static void test_wait_key_returns_queued_key_first(void)
{
    start();
    keys_press(&g.keys, SCAN_P);
    headless_push(HOST_EVENT_KEY_DOWN, SCAN_Q, 300);
    uint32_t before = host_time_ms();
    CHECK(wait_key(&g) == SCAN_P && host_time_ms() == before);
    CHECK(wait_key(&g) == SCAN_Q && host_time_ms() - before >= 300 && host_time_ms() - before < 310);
}

static void test_wait_ms_and_present(void)
{
    start();
    uint32_t before = host_time_ms();
    int presents = headless_present_count();
    wait_ms(&g, 203);
    CHECK(host_time_ms() - before == 203);
    CHECK(headless_present_count() - presents == 5);
    wait_ms(&g, 0);
    CHECK(host_time_ms() - before == 203);
}

enum { MARK = 99, MARK_FROM = 40, MARK_TO = 48, MARK_Y = 20, MAX_PICTURES = 400 };

static int places[MAX_PICTURES]; /* where the mark was in each picture; -1 if it was not there */
static int place_count;

static void note_place(void)
{
    const uint8_t *row = headless_last_pixels() + (PLAYFIELD_Y + MARK_Y) * SCREEN_W + PLAYFIELD_X;
    int x = 0;
    while (x < PLAYFIELD_W && row[x] != MARK) {
        x++;
    }
    if (place_count < MAX_PICTURES) {
        places[place_count++] = x < PLAYFIELD_W ? x : -1;
    }
}

/* Two updates that moved a mark by one column. The shown page itself does not have it. */
static void start_slide(void)
{
    static uint8_t pixels[8 * 8];
    static struct sprite_frame mark;
    static struct level_map map;
    static struct tile_set set;

    start();
    memset(pixels, MARK, sizeof pixels);
    mark.view.pixels = pixels;
    mark.view.stride = mark.view.width = mark.view.height = 8;
    map.width = MIN_MAP_COLS;
    set.tile_count = 1;
    set.tiles[0].frame_count = 1; /* an empty picture */
    for (int x = MARK_FROM; x <= MARK_TO; x += MARK_TO - MARK_FROM) {
        struct scene_sprite sprite = {0};
        sprite.id = ID_FIRST_FREE;
        sprite.frame = &mark;
        sprite.x = x;
        sprite.y = MARK_Y;
        scene_begin(&g.scenes, &set, &map, 0, 0);
        scene_add(&g.scenes, &sprite);
        scene_end(&g.scenes);
    }
}

static void watch_update(enum game_place place)
{
    place_count = 0;
    headless_on_present(note_place);
    wait_update(&g, place);
    headless_on_present(NULL);
}

static void test_smooth_update(void)
{
    start_slide();
    g.smooth = true;
    wait_update(&g, PLACE_ROOM);
    wait_update(&g, PLACE_ROOM); /* from here on, updates begin with a tick */
    watch_update(PLACE_ROOM);
    CHECK(place_count >= 8 && place_count < 40);
    CHECK(places[0] <= MARK_FROM + 1 && places[place_count - 1] >= MARK_TO - 1);
    for (int i = 1; i < place_count; i++) {
        CHECK(places[i] >= places[i - 1] && places[i] - places[i - 1] <= 1);
    }
}

static void test_classic_update(void)
{
    start_slide();
    wait_update(&g, PLACE_ROOM);
    watch_update(PLACE_ROOM);
    CHECK(place_count > 0 && places[0] == -1 && places[place_count - 1] == -1);
    g.smooth = true;
    watch_update(PLACE_TITLE);
    CHECK(place_count > 0 && places[0] == -1 && places[place_count - 1] == -1);
}

static uint32_t time_for_updates(bool smooth, uint32_t present_ms)
{
    start_slide();
    g.smooth = smooth;
    wait_update(&g, PLACE_ROOM);
    headless_set_present_time(present_ms);
    uint32_t begin = host_time_ms();
    for (int i = 0; i < 100; i++) {
        wait_update(&g, PLACE_ROOM);
    }
    headless_set_present_time(0);
    return host_time_ms() - begin;
}

static bool is_about(uint32_t time, uint32_t wanted)
{
    return time + 110 >= wanted && time <= wanted + 110;
}

static void test_smooth_pace(void)
{
    /* 100 updates of 2 ticks are 10985 ms; the byte counter's wrap-around makes one shorter now and then. */
    CHECK(is_about(time_for_updates(false, 0), 10930));
    CHECK(is_about(time_for_updates(true, 0), 10930));
    CHECK(is_about(time_for_updates(true, 17), 10930));
    CHECK(is_about(time_for_updates(true, 40), 10930));
}

static void test_smooth_after_a_long_stop(void)
{
    start_slide();
    g.smooth = true;
    wait_update(&g, PLACE_ROOM);
    headless_advance(60000);
    watch_update(PLACE_ROOM);
    CHECK(place_count <= 2 && places[0] == MARK_TO);
    uint32_t before = host_time_ms();
    wait_update(&g, PLACE_ROOM);
    CHECK(host_time_ms() - before >= 50);
}

static void press_and_release(uint8_t key, uint32_t delay_ms)
{
    headless_push(HOST_EVENT_KEY_DOWN, key, delay_ms);
    headless_push(HOST_EVENT_KEY_UP, key, delay_ms);
}

static void test_f9(void)
{
    start();
    g.key_repeat = true;
    press_and_release(SCAN_F9, 10);
    wait_ms(&g, 20);
    CHECK(g.smooth && !keys_pending(&g.keys) && !g.keys.down[SCAN_F9]);

    headless_push(HOST_EVENT_KEY_DOWN, SCAN_F9, 10); /* held: switches once */
    wait_update(&g, PLACE_ROOM);
    wait_update(&g, PLACE_ROOM);
    CHECK(presses(3000) == 0 && !g.smooth);
    headless_push(HOST_EVENT_KEY_UP, SCAN_F9, 0);

    press_and_release(SCAN_F9, 10);
    press_and_release(SCAN_M, 50);
    uint32_t before = host_time_ms();
    CHECK(wait_key(&g) == SCAN_M && g.smooth && host_time_ms() - before >= 50);
}

static int hook_calls;

static bool leave_at_second_call(struct game *game, enum game_place place, void *context)
{
    CHECK(game == &g && place == PLACE_TITLE && context == &hook_calls);
    headless_push(HOST_EVENT_KEY_DOWN, SCAN_M, 0);
    return ++hook_calls == 2;
}

static void press_enter(struct game *game, void *context)
{
    (void)context;
    keys_press(&game->keys, SCAN_ENTER);
}

static void test_hooks(void)
{
    start();
    g.hooks.context = &hook_calls;
    g.hooks.before_update = leave_at_second_call;
    g.hooks.before_key_wait = press_enter;
    CHECK(!wait_update(&g, PLACE_TITLE) && g.keys.down[SCAN_M]);
    g.keys.down[SCAN_M] = false;
    CHECK(wait_update(&g, PLACE_TITLE) && g.keys.down[SCAN_M]); /* the events still arrive */
    keys_flush(&g.keys);
    CHECK(wait_key(&g) == SCAN_ENTER);
}

/* Runs last of all at exit, after host_shutdown. */
static void check_shutdown(void)
{
    if (headless_shutdown_count() != 1) {
        _Exit(3);
    }
}

static int run_child(const char *what)
{
    atexit(check_shutdown);
    atexit(host_shutdown);
    start();
    headless_push(HOST_EVENT_QUIT, 0, 40);
    if (strcmp(what, "quit-update") == 0) {
        wait_update(&g, PLACE_ROOM);
        wait_update(&g, PLACE_ROOM);
    } else if (strcmp(what, "quit-ms") == 0) {
        wait_ms(&g, 1000);
    } else if (strcmp(what, "quit-key") == 0) {
        wait_key(&g);
    }
    return 5; /* the wait came back */
}

static void test_quit_in_every_wait(const char *program)
{
    static const char *const modes[] = {"quit-update", "quit-ms", "quit-key"};
    for (int i = 0; i < 3; i++) {
        char command[1000];
        snprintf(command, sizeof command, "\"%s\" %s", program, modes[i]);
        int status = system(command);
        CHECK(status == 0);
    }
}

int main(int argc, char **argv)
{
    if (argc == 2) {
        return run_child(argv[1]);
    }
    test_update_pace();
    test_no_burst_after_a_long_stop();
    test_pace_wraps();
    test_key_repeat();
    test_no_key_repeat_when_off();
    test_wait_key_returns_queued_key_first();
    test_wait_ms_and_present();
    test_smooth_update();
    test_classic_update();
    test_smooth_pace();
    test_smooth_after_a_long_stop();
    test_f9();
    test_hooks();
    test_quit_in_every_wait(argv[0]);
    return check_result();
}
