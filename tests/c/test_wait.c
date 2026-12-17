/* Run without arguments. The tests run this program again, as "test_wait quit-update" and so on. */
#include "game/wait.h"

#include <stdlib.h>

#include "host/headless/host_headless.h"
#include "tests/c/check.h"
#include "tests/c/fake_assets.h"

static game_t g;

static void start(void)
{
    memset(&g, 0, sizeof g);
    g.assets = make_fake_assets();
    render_init(&g.renderer);
    pacer_start(&g.motion.pacer, DEFAULT_FPS, 0, host_time_ms());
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

static void press_and_release(uint8_t key, uint32_t delay_ms)
{
    headless_push(HOST_EVENT_KEY_DOWN, key, delay_ms);
    headless_push(HOST_EVENT_KEY_UP, key, delay_ms);
}

static void test_f9(void)
{
    start();
    g.key_repeat = true;
    press_and_release(SCAN_F8, 10);
    wait_ms(&g, 20);
    CHECK(g.smooth && !keys_pending(&g.keys) && !g.keys.down[SCAN_F8]);

    headless_push(HOST_EVENT_KEY_DOWN, SCAN_F8, 10); /* held: switches once */
    wait_update(&g, PLACE_ROOM);
    wait_update(&g, PLACE_ROOM);
    CHECK(presses(3000) == 0 && !g.smooth);
    headless_push(HOST_EVENT_KEY_UP, SCAN_F8, 0);

    press_and_release(SCAN_F8, 10);
    press_and_release(SCAN_M, 50);
    uint32_t before = host_time_ms();
    CHECK(wait_key(&g) == SCAN_M && g.smooth && host_time_ms() - before >= 50);
}

static unsigned rate_after_f6(unsigned fps, bool original)
{
    start();
    pacer_start(&g.motion.pacer, fps, 0, host_time_ms());
    g.original = original;
    press_and_release(SCAN_F6, 10);
    wait_ms(&g, 20);
    CHECK(!keys_pending(&g.keys) && !g.keys.down[SCAN_F6]);
    return g.motion.pacer.fps;
}

static void test_f6(void)
{
    CHECK(rate_after_f6(30, false) == 60);
    CHECK(rate_after_f6(60, false) == 30);
    CHECK(rate_after_f6(144, false) == 60);
    CHECK(rate_after_f6(30, true) == 30);
}

static int hook_calls;

static bool leave_at_second_call(game_t *game, game_place_t place, void *context)
{
    CHECK(game == &g && place == PLACE_TITLE && context == &hook_calls);
    headless_push(HOST_EVENT_KEY_DOWN, SCAN_M, 0);
    return ++hook_calls == 2;
}

static void press_enter(game_t *game, void *context)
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
        int status = system(command); /* NOLINT(cert-env33-c): the test runs the game as a program of its own */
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
    test_f9();
    test_f6();
    test_hooks();
    test_quit_in_every_wait(argv[0]);
    return check_result();
}
