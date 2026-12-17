/* What must not happen when the game looks ahead. That it sees the right thing is checked by trace_main --smooth. */
#include "game/ahead.h"

#include "game/object.h"
#include "host/headless/host_headless.h"
#include "tests/c/check.h"
#include "tests/c/fake_assets.h"

static game_t g, before;

static void start(void)
{
    memset(&g, 0, sizeof g);
    g.assets = make_fake_assets();
    g.tile_set = &g.assets->tile_sets[0];
    g.map = g.assets->levels[0];
    g.level = 2;
    g.object_count = 1;
    g.objects[PLAYER].sprite = 1;
    g.objects[PLAYER].frame = 1;
    g.objects[PLAYER].kind = KIND_PLAYER;
    g.objects[PLAYER].hp = FULL_ENERGY;
    g.objects[PLAYER].x = 10;
    g.objects[PLAYER].y = 60;
    g.trail_slot = 1;
    g.last_tick = 77;
}

/* Looks ahead and checks that nobody could notice. */
static const scene_t *look(void)
{
    uint32_t time = host_time_ms();
    int pictures = headless_present_count();

    memcpy(&before, &g, sizeof g);
    const scene_t *scene = ahead_scene(&g);
    /* NOLINTNEXTLINE(bugprone-suspicious-memory-comparison,cert-exp42-c,cert-flp37-c): memcpy made both, padding too */
    CHECK(memcmp(&before, &g, sizeof g) == 0);
    CHECK(host_time_ms() == time && headless_present_count() == pictures);
    return scene;
}

static void test_plain_update(void)
{
    start();
    const scene_t *scene = look();
    CHECK(scene != NULL && scene->count >= 1);
    CHECK(look() != NULL);
}

static void press_with_ctrl(uint8_t key)
{
    start();
    keys_press(&g.keys, SCAN_CTRL);
    keys_flush(&g.keys);
    keys_press(&g.keys, key);
}

static void test_quit(void)
{
    press_with_ctrl(SCAN_Q);
    g.level = 1;
    CHECK(look() == NULL);
}

static void test_pause(void)
{
    press_with_ctrl(SCAN_P);
    CHECK(look() == NULL);
}

static void test_events_stay_queued(void)
{
    host_event_t event;

    start();
    headless_push(HOST_EVENT_KEY_DOWN, SCAN_RIGHT, 0);
    look();
    CHECK(host_poll_event(&event) && event.scan_code == SCAN_RIGHT);
}

static void test_walking_out(void)
{
    start();
    g.objects[PLAYER].x = -1;
    CHECK(look() == NULL);
}

static void test_before_the_room_is_shown(void)
{
    start();
    g.scroll_in_next = true;
    CHECK(look() == NULL);
}

int main(void)
{
    test_plain_update();
    test_quit();
    test_pause();
    test_events_stay_queued();
    test_walking_out();
    test_before_the_room_is_shown();
    return check_result();
}
