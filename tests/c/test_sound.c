/* When the game plays its tunes and effects. What they are is checked in test_tunes.c. */
#include "game/sound.h"

#include "game/keys.h"
#include "game/motion.h"
#include "game/object.h"
#include "game/room.h"
#include "game/screens.h"
#include "game/setup.h"
#include "game/wait.h"
#include "host/headless/host_headless.h"
#include "tests/c/check.h"
#include "tests/c/fake_assets.h"

enum {
    MAX_REPORTS = 200,
    MAX_PRESSES = 16,
    SETTLED = 6
};

enum {
    FLOOR_ROW = 7,
    BODY_ROWS = 19,
    PLAYER_Y = FLOOR_ROW * TILE_SIZE - BODY_ROWS,
    START_X = 4
};

enum {
    TITLE_TONES = 53,
    SCORES_TONES = 55,
    VICTORY_TONES = 62
};

typedef struct report {
    uint32_t time;
    int count; /* 0: stopped */
    int divisors[8]; /* the first ones */
    bool repeat;
    unsigned update;
    int shown_y; /* of the player, at the last picture before */
} report_t;

static game_t g;
static report_t reports[MAX_REPORTS];
static int report_count;
static unsigned update, last_update;
static int shown_y;

static struct {
    unsigned update;
    uint32_t delay;
    host_event_type_t type;
    uint8_t key;
} presses[MAX_PRESSES];

static int press_count;

static void note_sound(const host_tone_t *tones, int count, bool repeat)
{
    CHECK(report_count < MAX_REPORTS && count <= HOST_MAX_TONES && !g.ahead);
    report_t *report = &reports[report_count];
    memset(report, 0, sizeof *report);
    report->time = host_time_ms();
    report->count = count;
    report->repeat = repeat;
    report->update = update;
    report->shown_y = shown_y;
    for (int i = 0; i < count && i < 8; i++) {
        report->divisors[i] = tones[i].divisor;
    }
    if (report_count < MAX_REPORTS - 1) {
        report_count++;
    }
}

static void note_picture(void)
{
    shown_y = g.objects[PLAYER].y;
}

static bool before_update(game_t *game, game_place_t place, void *context)
{
    (void)game;
    (void)place;
    (void)context;
    update++;
    for (int i = 0; i < press_count; i++) {
        if (presses[i].update == update) {
            headless_push(presses[i].type, presses[i].key, presses[i].delay);
        }
    }
    return update == last_update;
}

static void press(unsigned at_update, uint32_t delay, host_event_type_t type, uint8_t key)
{
    presses[press_count].update = at_update;
    presses[press_count].delay = delay;
    presses[press_count].type = type;
    presses[press_count].key = key;
    press_count++;
}

/* A room with a floor, and the player on it. */
static void start(bool original)
{
    host_event_t event;

    while (host_poll_event(&event)) {
    }
    memset(&g, 0, sizeof g);
    make_fake_assets();
    fake.tile_sets[0].tiles[1].attribute = CLASS_SOLID;
    for (int level = 0; level < LEVEL_COUNT; level++) {
        fake.levels[level].width = 30;
        for (int col = 0; col < 30; col++) {
            fake.levels[level].tiles[col][FLOOR_ROW] = 1;
        }
    }
    for (int f = 0; f < fake.sprites[1].frame_count; f++) {
        fake.sprites[1].frames[f] = fake_frame(FAKE_SPRITE_COLOR, 2, BODY_ROWS);
    }
    g.assets = &fake;
    render_init(&g.renderer);
    g.level = 5;
    g.spawn_rate = NO_SPAWNS;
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
    g.sound_on = true;
    g.smooth = g.quick.on = true;
    g.original = original;
    g.hooks.before_update = before_update;
    g.next_id = ID_FIRST_FREE;
    g.trail_slot = 1;
    update = 0;
    press_count = 0;
    report_count = 0;
    headless_set_refresh_rate(0);
    pacer_start(&g.motion.pacer, 250, 0, host_time_ms());
    headless_set_time_limit(host_time_ms() + 600000);
    headless_on_sound(note_sound);
    headless_on_present(note_picture);
}

static void play(unsigned updates)
{
    last_update = updates;
    game_play_room(&g);
}

static void play_effect(sound_effect_t effect)
{
    sound_queue_effect(&g, effect);
    sound_play_queued(&g);
}

/* How many reports have this first divisor. */
static int heard(int divisor)
{
    int count = 0;

    for (int i = 0; i < report_count; i++) {
        count += reports[i].count > 0 && reports[i].divisors[0] == divisor;
    }
    return count;
}

enum {
    SHOT = 3000,
    LAND = 10000,
    STOMP = 9000,
    DYING = 10,
    LOCKED = 1000,
    JINGLE = 4000,
    TITLE = 2838,
    SCORES = 5677,
    VICTORY = 6751
};

static void test_effects_in_a_row(void)
{
    start(false);
    sound_queue_effect(&g, SOUND_LAND);
    sound_queue_effect(&g, SOUND_STOMP);
    sound_queue_effect(&g, SOUND_SHOT);
    sound_queue_effect(&g, SOUND_DYING);
    sound_queue_effect(&g, SOUND_LOCKED);
    sound_play_queued(&g);
    CHECK(report_count == 1 && reports[0].count == 4 && !reports[0].repeat);
    CHECK(reports[0].divisors[0] == LAND && reports[0].divisors[1] == STOMP && reports[0].divisors[2] == SHOT);
    CHECK(reports[0].divisors[3] == DYING);
    sound_play_queued(&g);
    CHECK(report_count == 1 && g.sound_queue_count == 0);
}

static void test_original_stands_still(void)
{
    for (int original = 0; original < 2; original++) {
        start(original);
        headless_push(HOST_EVENT_KEY_DOWN, SCAN_RIGHT, 100);
        uint32_t before = host_time_ms();
        play_effect(SOUND_EXTRA_LIFE);
        uint32_t took = host_time_ms() - before;
        CHECK(report_count == 1 && reports[0].count == 3 && reports[0].divisors[0] == JINGLE);
        if (original) {
            CHECK(took >= 300 && took <= 320 && g.keys.down[SCAN_RIGHT]);
        } else {
            CHECK(took == 0);
        }
    }
}

static void test_nothing_under_a_tune_or_with_sound_off(void)
{
    for (int tune = 0; tune < 2; tune++) {
        start(true);
        if (tune) {
            sound_play_tune(&g, TUNE_TITLE);
        } else {
            g.sound_on = false;
            sound_play_tune(&g, TUNE_TITLE);
        }
        CHECK(report_count == tune);
        uint32_t before = host_time_ms();
        play_effect(SOUND_EXTRA_LIFE);
        CHECK(report_count == tune && g.sound_queue_count == 0 && host_time_ms() == before);
    }
}

static void test_jingle_is_not_cut(void)
{
    start(false);
    play_effect(SOUND_EXTRA_LIFE);
    headless_advance(100);
    play_effect(SOUND_LAND);
    CHECK(report_count == 1);
    headless_advance(210);
    play_effect(SOUND_LAND);
    CHECK(report_count == 2 && heard(LAND) == 1);
}

static void test_new_effect_replaces_the_old(void)
{
    start(false);
    play_effect(SOUND_LAND);
    headless_advance(5);
    play_effect(SOUND_LAND);
    CHECK(report_count == 2);
}

/* Each jump ends with one landing, and it is heard before the picture that shows it. */
static void test_landing_sounds_at_once(void)
{
    int between = 0;

    for (uint32_t delay = 0; delay < 110; delay += 10) {
        start(false);
        press(SETTLED, delay, HOST_EVENT_KEY_DOWN, SCAN_UP);
        press(SETTLED + 1, delay, HOST_EVENT_KEY_UP, SCAN_UP);
        play(SETTLED + 20);
        CHECK(heard(LAND) == 1 && report_count == 1);
        CHECK(reports[0].shown_y < PLAYER_Y);
        between += reports[0].time - g.update_at_ms != 0;
    }
    CHECK(between > 0);
}

static void test_original_landing(void)
{
    start(true);
    press(SETTLED, 0, HOST_EVENT_KEY_DOWN, SCAN_UP);
    press(SETTLED + 1, 0, HOST_EVENT_KEY_UP, SCAN_UP);
    play(SETTLED + 20);
    CHECK(heard(LAND) == 1 && report_count == 1);
}

/* Every picture may look ahead; a shot, a locked door and the board are heard once. */
static void test_looking_ahead_is_silent(void)
{
    start(false);
    g.item_flags[SLOT_FIREBALL] = true;
    press(SETTLED, 20, HOST_EVENT_KEY_DOWN, SCAN_SPACE);
    press(SETTLED + 1, 20, HOST_EVENT_KEY_UP, SCAN_SPACE);
    play(SETTLED + 12);
    CHECK(heard(SHOT) == 1 && report_count == 1);

    start(false);
    obj_spawn(&g, START_X, PLAYER_Y, 1, 5, KIND_DOOR, 1);
    g.objects[2].aux = DOOR_NEEDS_KEY;
    g.objects[2].persistent = true;
    press(SETTLED, 20, HOST_EVENT_KEY_DOWN, SCAN_DOWN);
    press(SETTLED + 1, 0, HOST_EVENT_KEY_UP, SCAN_DOWN);
    play(SETTLED + 12);
    CHECK(heard(LOCKED) >= 1 && heard(LOCKED) <= 2 && report_count == heard(LOCKED));

    start(false);
    obj_spawn(&g, START_X, PLAYER_Y, 1, 5, KIND_DOOR, 1);
    g.objects[2].aux = DOOR_HIGH_SCORES;
    g.objects[2].persistent = true;
    press(SETTLED, 20, HOST_EVENT_KEY_DOWN, SCAN_DOWN);
    press(SETTLED, 60, HOST_EVENT_KEY_UP, SCAN_DOWN);
    press(SETTLED, 900, HOST_EVENT_KEY_DOWN, SCAN_ENTER);
    play(SETTLED + 12);
    CHECK(report_count == 2 && reports[0].count == SCORES_TONES && reports[0].repeat);
    CHECK(reports[1].count == TITLE_TONES && reports[1].divisors[0] == TITLE && reports[1].repeat);
}

static void test_level_change(void)
{
    start(false);
    sound_play_tune(&g, TUNE_TITLE);
    lvl_setup_level(&g);
    CHECK(report_count == 2 && reports[1].count == 0);
    play_effect(SOUND_DYING);
    lvl_setup_level(&g); /* the sweep goes on */
    CHECK(report_count == 3 && reports[2].divisors[0] == DYING);
}

static void press_ctrl_s(unsigned at_update)
{
    press(at_update, 0, HOST_EVENT_KEY_DOWN, SCAN_CTRL);
    press(at_update, 1, HOST_EVENT_KEY_DOWN, SCAN_S);
    press(at_update, 40, HOST_EVENT_KEY_UP, SCAN_S);
    press(at_update, 41, HOST_EVENT_KEY_UP, SCAN_CTRL);
}

static void test_ctrl_s(void)
{
    start(false); /* in the lobby */
    g.level = 1;
    sound_play_tune(&g, TUNE_TITLE);
    press_ctrl_s(SETTLED);
    press_ctrl_s(SETTLED + 4);
    play(SETTLED + 10);
    CHECK(report_count == 3 && reports[1].count == 0 && reports[2].count == TITLE_TONES && reports[2].repeat);

    start(false); /* in a level */
    press_ctrl_s(SETTLED);
    press_ctrl_s(SETTLED + 4);
    play(SETTLED + 10);
    CHECK(report_count == 1 && reports[0].count == 0 && g.sound_on);

    start(false); /* an effect stops too, and the jingle no longer keeps others out */
    play_effect(SOUND_EXTRA_LIFE);
    sound_stop_all(&g);
    play_effect(SOUND_LAND);
    CHECK(report_count == 3 && reports[1].count == 0 && heard(LAND) == 1);
}

static void test_switching_while_standing_still(void)
{
    start(true);
    headless_push(HOST_EVENT_KEY_DOWN, SCAN_F9, 100);
    headless_push(HOST_EVENT_KEY_DOWN, SCAN_LEFT, 150);
    uint32_t before = host_time_ms();
    play_effect(SOUND_EXTRA_LIFE);
    CHECK(!g.original && report_count == 1);
    CHECK(host_time_ms() - before >= 300 && host_time_ms() - before <= 320 && g.keys.down[SCAN_LEFT]);
    play_effect(SOUND_LAND);
    CHECK(report_count == 2);
}

static void test_screens_start_their_tunes(void)
{
    start(false);
    headless_push(HOST_EVENT_KEY_DOWN, SCAN_ENTER, 500);
    scr_show_victory(&g);
    CHECK(report_count == 1 && reports[0].count == VICTORY_TONES && reports[0].divisors[0] == VICTORY);
    CHECK(reports[0].repeat);

    start(false);
    g.score_path = "test_sound.dat";
    g.score = 500;
    headless_push(HOST_EVENT_KEY_DOWN, SCAN_ENTER, 500);
    headless_push(HOST_EVENT_KEY_UP, SCAN_ENTER, 10);
    headless_push(HOST_EVENT_KEY_DOWN, SCAN_ENTER, 900);
    hs_enter_name(&g, 1);
    CHECK(report_count == 1 && reports[0].count == SCORES_TONES && reports[0].divisors[0] == SCORES);
    remove("test_sound.dat");
}

/* Nothing reaches the host from a copy that looks ahead, whatever it comes to call one day. */
static void test_a_copy_is_silent(void)
{
    start(true);
    sound_play_tune(&g, TUNE_TITLE);
    report_count = 0;
    static game_t copy;
    copy = g;
    copy.ahead = true;
    uint32_t before = host_time_ms();
    sound_play_tune(&copy, TUNE_VICTORY);
    sound_stop_tune(&copy);
    sound_stop_all(&copy);
    copy.sound.tune_playing = false;
    sound_queue_effect(&copy, SOUND_EXTRA_LIFE);
    sound_play_queued(&copy);
    CHECK(report_count == 0 && host_time_ms() == before);
}

/* Original keeps the clicks between the notes, as the PC had them; F9 switches in the middle of a tune. */
static void test_clicks_only_in_original(void)
{
    start(false);
    sound_mode_changed(&g);
    CHECK(headless_sound_is_soft());
    for (int i = 0; i < 2; i++) {
        headless_push(HOST_EVENT_KEY_DOWN, SCAN_F9, 1);
        wait_ms(&g, 50);
        CHECK(headless_sound_is_soft() == !g.original);
    }
}

int main(void)
{
    test_effects_in_a_row();
    test_original_stands_still();
    test_nothing_under_a_tune_or_with_sound_off();
    test_jingle_is_not_cut();
    test_new_effect_replaces_the_old();
    test_landing_sounds_at_once();
    test_original_landing();
    test_looking_ahead_is_silent();
    test_level_change();
    test_ctrl_s();
    test_switching_while_standing_still();
    test_screens_start_their_tunes();
    test_a_copy_is_silent();
    test_clicks_only_in_original();
    return check_result();
}
