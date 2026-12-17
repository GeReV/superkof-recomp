/* Smooth motion in a small room with the game's real rules: what the player sees after pressing a key, and when. */
#include "game/motion.h"

#include <stdlib.h>

#include "game/object.h"
#include "game/room.h"
#include "game/wait.h"
#include "host/headless/host_headless.h"
#include "tests/c/check.h"
#include "tests/c/fake_assets.h"

enum {
    FLOOR_ROW = 7,
    PLAYER_Y = FLOOR_ROW * TILE_SIZE - 16,
    START_X = 4,
    SETTLED = 6
};

enum {
    BELOW_SIGN = 40 * SCREEN_W /* the sign that F8 shows ends above */
};

enum {
    STALE = 201 /* no art has this colour */
};

enum {
    MAX_PICTURES = 4000,
    SPRITE_COMPANION = 32
};

typedef struct picture {
    uint32_t time;
    int x;      /* the player's, in pixels; PLAYFIELD_W before the room is drawn */
    int rule_x; /* where the rules have the player and the camera */
    unsigned update;
    bool classic; /* it is the shown page itself */
    bool stale;   /* it was composed before something else covered the room */
} picture_t;

typedef struct press {
    unsigned update;
    uint32_t delay;
    host_event_type_t type;
    uint8_t key;
} press_t;

static game_t g;
static picture_t pictures[MAX_PICTURES];
static int picture_count;
static press_t presses[40];
static int press_count;
static unsigned update, last_update;
static uint32_t press_time; /* of the last scripted event */
static uint32_t update_times[200];
static unsigned key_waits[10]; /* the updates in which the game waited for a key */
static int key_wait_count;
static uint32_t key_wait_ms;
static unsigned stop_at; /* the computer sleeps before this update */

static void note_picture(void)
{
    const uint8_t *pixels = headless_last_pixels();
    const uint8_t *row = pixels + (size_t)(PLAYFIELD_Y + PLAYER_Y + 8) * SCREEN_W + PLAYFIELD_X;
    int x = 0;

    while (x < PLAYFIELD_W && row[x] != FAKE_SPRITE_COLOR) {
        x++;
    }
    if (picture_count < MAX_PICTURES) {
        picture_t *picture = &pictures[picture_count++];
        picture->time = host_time_ms();
        picture->x = x;
        picture->rule_x = (g.objects[PLAYER].x - g.scroll_x) * COLUMN_W;
        picture->update = update;
        picture->stale = pixels[0] == STALE;
        picture->classic = memcmp(pixels + BELOW_SIGN, render_shown_pixels(&g.renderer) + BELOW_SIGN,
                                  SCREEN_W * SCREEN_H - BELOW_SIGN) == 0;
    }
}

static bool before_update(game_t *game, game_place_t place, void *context)
{
    (void)game;
    (void)place;
    (void)context;
    update_times[update % 200] = host_time_ms();
    update++;
    for (int i = 0; i < press_count; i++) {
        if (presses[i].update == update) {
            headless_push(presses[i].type, presses[i].key, presses[i].delay);
            press_time = host_time_ms() + presses[i].delay;
        }
    }
    if (update == stop_at) {
        headless_advance(60000);
    }
    return update == last_update;
}

static void press_enter(game_t *game, void *context)
{
    (void)context;
    headless_advance(key_wait_ms);
    memset(g.renderer.pages[COMPOSED_PAGE], STALE, sizeof g.renderer.pages[COMPOSED_PAGE]);
    keys_press(&game->keys, SCAN_ENTER);
    if (key_wait_count < 10) {
        key_waits[key_wait_count++] = update;
    }
}

static void start(void)
{
    memset(&g, 0, sizeof g);
    make_fake_assets();
    fake.tile_sets[0].tiles[1].attribute = CLASS_SOLID;
    for (int col = 0; col < 14; col++) {
        fake.levels[4].tiles[col][FLOOR_ROW] = 1;
    }
    for (int f = 0; f < fake.sprites[SPRITE_COMPANION].frame_count; f++) {
        fake.sprites[SPRITE_COMPANION].frames[f].view.height = 1; /* out of the row that is searched */
    }
    g.assets = &fake;
    render_init(&g.renderer);
    g.level = 5;
    g.tile_set = &fake.tile_sets[0];
    g.map = fake.levels[4];
    g.object_count = 1;
    g.lives = 3;
    g.objects[PLAYER].sprite = 1;
    g.objects[PLAYER].frame = 1;
    g.objects[PLAYER].kind = KIND_PLAYER;
    g.objects[PLAYER].hp = FULL_ENERGY;
    g.objects[PLAYER].x = START_X;
    g.objects[PLAYER].y = PLAYER_Y;
    g.next_life_score = 10000;
    g.smooth = true;
    g.hooks.before_update = before_update;
    g.hooks.before_key_wait = press_enter;
    g.next_id = ID_FIRST_FREE;
    update = 0;
    press_count = 0;
    picture_count = 0;
    stop_at = 0;
    headless_set_refresh_rate(0);
    pacer_start(&g.motion.pacer, 250, 0, host_time_ms());
    key_wait_count = 0;
    key_wait_ms = 1000;
}

static void set_rate(unsigned fps, unsigned refresh)
{
    headless_set_refresh_rate(refresh);
    pacer_start(&g.motion.pacer, fps, host_set_frame_rate(fps), host_time_ms());
}

static void press(unsigned at_update, uint32_t delay, host_event_type_t type, uint8_t key)
{
    press_t *next = &presses[press_count++];
    next->update = at_update;
    next->delay = delay;
    next->type = type;
    next->key = key;
}

static void down(unsigned at_update, uint32_t delay, uint8_t key)
{
    press(at_update, delay, HOST_EVENT_KEY_DOWN, key);
}

static void up(unsigned at_update, uint32_t delay, uint8_t key)
{
    press(at_update, delay, HOST_EVENT_KEY_UP, key);
}

static void play(unsigned updates)
{
    last_update = updates;
    headless_set_time_limit(host_time_ms() + 600000);
    headless_on_present(note_picture);
    game_play_room(&g);
    headless_on_present(NULL);
}

/* The largest step between two pictures from this update on. */
static int largest_step(unsigned from_update)
{
    int largest = 0;
    for (int i = 1; i < picture_count; i++) {
        int step = abs(pictures[i].x - pictures[i - 1].x);
        if (pictures[i - 1].update >= from_update && step > largest) {
            largest = step;
        }
    }
    return largest;
}

static bool ever_steps_left(void)
{
    for (int i = 1; i < picture_count; i++) {
        if (pictures[i - 1].update >= SETTLED - 1 && pictures[i].x < pictures[i - 1].x) {
            return true;
        }
    }
    return false;
}

static bool ends_where_the_rules_say(void)
{
    const picture_t *last = &pictures[picture_count - 1];
    return last->x == last->rule_x;
}

/* The first picture from this update on that belongs to a slide. */
static const picture_t *first_sliding(unsigned from_update)
{
    for (int i = 0; i < picture_count; i++) {
        if (pictures[i].update >= from_update && !pictures[i].classic) {
            return &pictures[i];
        }
    }
    return &pictures[picture_count - 1];
}

static void test_quick_response(void)
{
    for (uint32_t delay = 0; delay <= 100; delay += 10) {
        start();
        down(SETTLED, delay, SCAN_RIGHT);
        play(SETTLED + 4);
        uint32_t moved_at = 0;
        for (int i = 0; i < picture_count && moved_at == 0; i++) {
            if (pictures[i].update >= SETTLED && pictures[i].x > START_X * COLUMN_W) {
                moved_at = pictures[i].time;
            }
        }
        CHECK(moved_at >= press_time && moved_at - press_time <= 20);
        CHECK(largest_step(SETTLED - 1) <= 3 && !ever_steps_left());
    }
}

/* The time from a key press to the first picture with a moved player, the worst of some. */
static uint32_t slowest_response(unsigned fps, unsigned refresh)
{
    uint32_t slowest = 0;
    for (uint32_t delay = 0; delay <= 100; delay += 5) {
        start();
        set_rate(fps, refresh);
        down(SETTLED, delay, SCAN_RIGHT);
        play(SETTLED + 4);
        for (int i = 0; i < picture_count; i++) {
            if (pictures[i].update >= SETTLED && pictures[i].x > START_X * COLUMN_W) {
                uint32_t took = pictures[i].time - press_time;
                slowest = took > slowest ? took : slowest;
                break;
            }
        }
    }
    return slowest;
}

static void test_response_at_other_rates(void)
{
    CHECK(slowest_response(30, 0) <= 34);
    CHECK(slowest_response(60, 0) <= 20);
    CHECK(slowest_response(144, 0) <= 20);
    /* Here the time until the picture is on the screen counts too. */
    CHECK(slowest_response(30, 60) <= 60);
    CHECK(slowest_response(60, 60) <= 42);
}

static void test_picture_rate(void)
{
    static const unsigned rates[] = {30, 60, 75, 144, 240};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        start();
        set_rate(rates[i], 0);
        play(93);
        uint32_t time = pictures[picture_count - 1].time - pictures[0].time;
        double rate = (picture_count - 1) * 1000.0 / time;
        CHECK(rate > rates[i] * 0.98 && rate < rates[i] * 1.02);
    }
}

/* At 30 on a 60 Hz display: each picture is there for two refreshes, and each moves the walking player. */
static void test_thirty_on_sixty(void)
{
    start();
    set_rate(30, 60);
    down(SETTLED, 0, SCAN_RIGHT);
    play(SETTLED + 11);
    int same = 0;
    int runs = 0;
    for (int i = 1; i < picture_count; i++) {
        if (pictures[i - 1].update <= SETTLED + 1 || pictures[i].x >= 14 * COLUMN_W) {
            continue; /* from there on the camera moves instead */
        }
        int step = pictures[i].x - pictures[i - 1].x;
        if (step == 0) {
            same++;
            continue;
        }
        CHECK(step == 2 || step == 3);
        CHECK(runs == 0 || same == 1);
        same = 0;
        runs++;
    }
    CHECK(runs >= 15);
}

static void test_stops_where_the_rules_say(void)
{
    for (uint32_t delay = 0; delay <= 100; delay += 10) {
        start();
        down(SETTLED, 0, SCAN_RIGHT);
        up(SETTLED + 4, delay, SCAN_RIGHT);
        play(SETTLED + 8);
        CHECK(largest_step(SETTLED - 1) <= 3 && ends_where_the_rules_say());
        CHECK(pictures[picture_count - 1].x > START_X * COLUMN_W);
    }
}

static void test_turning_round(void)
{
    for (uint32_t delay = 0; delay <= 100; delay += 10) {
        start();
        down(SETTLED, 0, SCAN_RIGHT);
        up(SETTLED + 5, delay, SCAN_RIGHT);
        down(SETTLED + 5, delay, SCAN_LEFT);
        up(SETTLED + 7, 0, SCAN_LEFT);
        play(SETTLED + 11);
        CHECK(largest_step(SETTLED - 1) <= 3 && ends_where_the_rules_say());
    }
}

static void test_nervous_fingers(void)
{
    start();
    for (uint32_t i = 0; i < 3; i++) {
        down(SETTLED, 20 * i, SCAN_RIGHT);
        up(SETTLED, 20 * i + 10, SCAN_RIGHT);
    }
    play(SETTLED + 4);
    CHECK(largest_step(SETTLED - 1) <= 3 && ends_where_the_rules_say());
}

/* A tap between two updates, at the beginning, in the middle or at the end of the wait, counts at the next one. */
static void test_short_tap(void)
{
    for (uint32_t delay = 0; delay <= 80; delay += 20) {
        start();
        down(SETTLED, delay, SCAN_UP);
        up(SETTLED, delay + 15, SCAN_UP);
        play(SETTLED + 2);
        CHECK(g.objects[PLAYER].y < PLAYER_Y && !g.keys.down[SCAN_UP]);

        start();
        g.smooth = false;
        down(SETTLED, delay, SCAN_UP);
        up(SETTLED, delay + 15, SCAN_UP);
        play(SETTLED + 2);
        CHECK(g.objects[PLAYER].y == PLAYER_Y && !g.keys.down[SCAN_UP]);
    }
}

static void test_tap_and_f9(void)
{
    start();
    down(SETTLED, 10, SCAN_UP);
    up(SETTLED, 20, SCAN_UP);
    down(SETTLED, 30, SCAN_F8);
    play(SETTLED + 2);
    CHECK(g.objects[PLAYER].y == PLAYER_Y && !g.keys.down[SCAN_UP]);
}

/* Holding a key longer than a tap must not add a step after it is released. */
static void test_no_step_too_many(void)
{
    for (uint32_t delay = 0; delay <= 100; delay += 10) {
        start();
        g.key_repeat = true;
        down(SETTLED, 0, SCAN_RIGHT);
        up(SETTLED + 8, delay, SCAN_RIGHT);
        play(SETTLED + 12);
        CHECK(g.objects[PLAYER].x == START_X + 8);
    }
}

static void test_wall(void)
{
    start();
    g.map.tiles[START_X / 2 + 1][FLOOR_ROW - 1] = 1;
    down(SETTLED, 30, SCAN_RIGHT);
    play(SETTLED + 8);
    CHECK(g.objects[PLAYER].x == START_X && largest_step(SETTLED - 1) == 0);
}

static void test_steady_walk(void)
{
    start();
    down(SETTLED, 0, SCAN_RIGHT);
    play(SETTLED + 9);
    for (int i = 1; i < picture_count; i++) {
        if (pictures[i - 1].update > SETTLED + 1) {
            CHECK(pictures[i].x - pictures[i - 1].x <= 1);
        }
    }
    CHECK(pictures[picture_count - 1].x >= pictures[picture_count - 1].rule_x + COLUMN_W - 1);
}

/* Wherever the room was covered before, everything starts from its place on the shown page. */
static void test_first_pictures(void)
{
    start();
    g.scroll_in_next = true;
    keys_press(&g.keys, SCAN_RIGHT);
    down(SETTLED, 0, SCAN_CTRL);
    down(SETTLED, 0, SCAN_P);
    up(SETTLED + 2, 0, SCAN_CTRL);
    down(SETTLED + 4, 0, SCAN_F1);
    play(SETTLED + 10);
    CHECK(!pictures[picture_count - 1].classic);
    CHECK(key_wait_count >= 2 && key_waits[0] == SETTLED && key_waits[key_wait_count - 1] > SETTLED);
    for (int i = 0; i < key_wait_count; i++) {
        const picture_t *first = first_sliding(key_waits[i] + 1);
        CHECK(first->x == first->rule_x);
    }
}

/* With fewer new pictures than refreshes, the old one is shown again. Not after the room was covered. */
static void test_nothing_stale(void)
{
    static const unsigned rates[][2] = {{30, 60}, {60, 144}, {60, 60}, {30, 0}};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        for (uint32_t extra = 0; extra < 70; extra += 7) {
            start();
            memset(g.renderer.pages[COMPOSED_PAGE], STALE, sizeof g.renderer.pages[COMPOSED_PAGE]);
            set_rate(rates[i][0], rates[i][1]);
            key_wait_ms = 1000 + extra;
            g.scroll_in_next = true;
            keys_press(&g.keys, SCAN_RIGHT);
            down(SETTLED, 0, SCAN_F1);
            play(SETTLED + 6);
            int stale = 0;
            for (int k = 0; k < picture_count; k++) {
                stale += pictures[k].stale;
            }
            CHECK(stale == 0 && key_wait_count > 0);
        }
    }
}

/* After a pause the game takes two steps in a row. The picture catches up quickly, but does not hop. */
static void test_no_hop_after_a_pause(void)
{
    for (uint32_t extra = 0; extra < 110; extra += 10) {
        start();
        set_rate(60, 60);
        key_wait_ms = 1000 + extra;
        down(SETTLED - 2, 0, SCAN_RIGHT);
        down(SETTLED, 0, SCAN_CTRL);
        down(SETTLED, 0, SCAN_P);
        up(SETTLED + 2, 0, SCAN_CTRL);
        play(SETTLED + 6);
        for (int i = 1; i < picture_count; i++) {
            if (pictures[i - 1].update > SETTLED) {
                CHECK(pictures[i].x - pictures[i - 1].x <= 5);
            }
        }
    }
}

static void test_f9_in_a_slide(void)
{
    start();
    down(SETTLED, 0, SCAN_RIGHT);
    down(SETTLED + 2, 50, SCAN_F8);
    down(SETTLED + 4, 50, SCAN_F8);
    play(SETTLED + 7);
    bool was_off = false;
    for (int i = 1; i < picture_count; i++) {
        const picture_t *picture = &pictures[i];
        if (picture->update == SETTLED + 3) {
            was_off = true;
            CHECK(picture->classic);
        }
        if (picture->update > SETTLED + 4) {
            CHECK(picture->x - pictures[i - 1].x <= 3 && picture->x >= pictures[i - 1].x);
        }
    }
    CHECK(was_off && !pictures[picture_count - 1].classic);
}

static uint32_t time_for_updates_at(unsigned fps, unsigned refresh, bool smooth, uint32_t present_ms)
{
    start();
    set_rate(fps, refresh);
    g.smooth = smooth;
    g.key_repeat = true;
    g.map.tiles[12][FLOOR_ROW - 1] = 1; /* or the player leaves the room */
    down(SETTLED, 0, SCAN_RIGHT);
    headless_set_present_time(present_ms);
    play(SETTLED + 101);
    headless_set_present_time(0);
    return update_times[SETTLED + 100] - update_times[SETTLED];
}

static uint32_t time_for_updates(bool smooth, uint32_t present_ms)
{
    return time_for_updates_at(60, 0, smooth, present_ms);
}

static bool is_about(uint32_t time, uint32_t wanted)
{
    return time + 110 >= wanted && time <= wanted + 110;
}

static void test_pace(void)
{
    /* 100 updates of 2 ticks are 10985 ms; the byte counter's wrap-around makes one shorter now and then. */
    CHECK(is_about(time_for_updates(false, 0), 10930));
    CHECK(is_about(time_for_updates(true, 0), 10930));
    CHECK(is_about(time_for_updates(true, 17), 10930));
    CHECK(is_about(time_for_updates(true, 40), 10930));
    CHECK(is_about(time_for_updates_at(10, 0, true, 0), 10930));
    CHECK(is_about(time_for_updates_at(240, 0, true, 17), 10930)); /* more than the computer can do */
    CHECK(is_about(time_for_updates_at(30, 60, true, 0), 10930));
    CHECK(is_about(time_for_updates_at(60, 60, true, 0), 10930));
    CHECK(is_about(time_for_updates_at(60, 144, true, 0), 10930));
}

static void test_after_a_long_stop(void)
{
    start();
    stop_at = SETTLED;
    down(SETTLED - 2, 0, SCAN_RIGHT);
    play(SETTLED + 4);
    CHECK(update_times[SETTLED + 1] - update_times[SETTLED] >= 50);
    CHECK(update_times[SETTLED + 2] - update_times[SETTLED + 1] >= 50);
    CHECK(g.objects[PLAYER].x <= START_X + 7);
}

static void test_only_in_rooms(void)
{
    start();
    down(SETTLED, 0, SCAN_RIGHT);
    play(SETTLED + 4);
    picture_count = 0;
    g.hooks.before_update = NULL;
    headless_on_present(note_picture);
    wait_update(&g, PLACE_TITLE);
    wait_update(&g, PLACE_TITLE);
    headless_on_present(NULL);
    for (int i = 0; i < picture_count; i++) {
        CHECK(pictures[i].classic);
    }
    CHECK(picture_count > 0);
}

int main(void)
{
    test_quick_response();
    test_response_at_other_rates();
    test_picture_rate();
    test_thirty_on_sixty();
    test_stops_where_the_rules_say();
    test_turning_round();
    test_nervous_fingers();
    test_short_tap();
    test_tap_and_f9();
    test_no_step_too_many();
    test_wall();
    test_steady_walk();
    test_first_pictures();
    test_nothing_stale();
    test_no_hop_after_a_pause();
    test_f9_in_a_slide();
    test_pace();
    test_after_a_long_stop();
    test_only_in_rooms();
    return check_result();
}
