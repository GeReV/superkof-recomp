/* Fast movement in a small room: what the player sees, and that the original's jumps and gaps stay what they are. */
#include "game/quick.h"

#include <stdlib.h>

#include "game/collision.h"
#include "game/motion.h"
#include "game/object.h"
#include "game/room.h"
#include "host/headless/host_headless.h"
#include "tests/c/check.h"
#include "tests/c/fake_assets.h"

enum { FLOOR_ROW = 7, BODY_ROWS = 19, PLAYER_Y = FLOOR_ROW * TILE_SIZE - BODY_ROWS, START_X = 4, SETTLED = 6 };
enum { MAX_PICTURES = 4000, SPRITE_COMPANION = 32, SPRITE_ITEM = 16 };

struct picture {
    uint32_t time;
    int x, y;
    unsigned update;
};

struct press {
    unsigned update;
    uint32_t delay;
    enum host_event_type type;
    uint8_t key;
};

static struct game g;
static struct picture pictures[MAX_PICTURES];
static int picture_count;
static struct press presses[40];
static int press_count;
static unsigned update, last_update;
static uint32_t press_time;

/* Finds the player's top left corner. */
static void note_picture(void)
{
    const uint8_t *pixels = headless_last_pixels();

    for (int y = 0; y < PLAYFIELD_H; y++) {
        const uint8_t *row = pixels + (PLAYFIELD_Y + y) * SCREEN_W + PLAYFIELD_X;
        for (int x = 0; x < PLAYFIELD_W; x++) {
            if (row[x] == FAKE_SPRITE_COLOR && picture_count < MAX_PICTURES) {
                struct picture *picture = &pictures[picture_count++];
                picture->time = host_time_ms();
                picture->x = x;
                picture->y = y;
                picture->update = update;
                return;
            }
        }
    }
}

static bool before_update(struct game *game, enum game_place place, void *context)
{
    (void)game;
    (void)place;
    (void)context;
    update++;
    for (int i = 0; i < press_count; i++) {
        if (presses[i].update == update) {
            headless_push(presses[i].type, presses[i].key, presses[i].delay);
            press_time = host_time_ms() + presses[i].delay;
        }
    }
    return update == last_update;
}

static void start(bool quick)
{
    memset(&g, 0, sizeof g);
    make_fake_assets();
    fake.tile_sets[0].tiles[1].attribute = CLASS_SOLID;
    fake.levels[4].width = 30;
    for (int col = 0; col < 30; col++) {
        fake.levels[4].tiles[col][FLOOR_ROW] = 1;
    }
    for (int f = 0; f < fake.sprites[1].frame_count; f++) {
        fake.sprites[1].frames[f] = fake_frame(FAKE_SPRITE_COLOR, 2, BODY_ROWS);
    }
    for (int f = 0; f < fake.sprites[SPRITE_COMPANION].frame_count; f++) {
        fake.sprites[SPRITE_COMPANION].frames[f].view.height = 0;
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
    g.smooth = true;
    g.quick.on = quick;
    g.hooks.before_update = before_update;
    g.next_id = ID_FIRST_FREE;
    update = 0;
    press_count = 0;
    picture_count = 0;
    headless_set_refresh_rate(0);
    pacer_start(&g.motion.pacer, 250, 0, host_time_ms());
}

static void set_rate(unsigned fps, unsigned refresh)
{
    headless_set_refresh_rate(refresh);
    pacer_start(&g.motion.pacer, fps, host_set_frame_rate(fps), host_time_ms());
}

static void press(unsigned at_update, uint32_t delay, enum host_event_type type, uint8_t key)
{
    struct press *next = &presses[press_count++];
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

static const struct picture *last_picture(void)
{
    return &pictures[picture_count - 1];
}

static bool ever_goes_back(void)
{
    for (int i = 1; i < picture_count; i++) {
        if (pictures[i].x < pictures[i - 1].x) {
            return true;
        }
    }
    return false;
}

/* Taps of any length, at any moment, at 30 and at 250 pictures a second: never back, and on to a whole column. */
static void test_taps(void)
{
    for (int slow = 0; slow < 2; slow++) {
        for (uint32_t at = 0; at <= 100; at += 10) {
            for (uint32_t length = 5; length <= 250; length += 35) {
                start(true);
                if (slow) {
                    set_rate(30, 60);
                }
                down(SETTLED, at, SCAN_RIGHT);
                up(SETTLED, at + length, SCAN_RIGHT);
                play(SETTLED + 7);
                int way = last_picture()->x - START_X * COLUMN_W;
                CHECK(!ever_goes_back());
                CHECK(way >= COLUMN_W && way % COLUMN_W == 0);
                CHECK(way <= ((int)length / 110 + 2) * COLUMN_W);
                CHECK(length > 80 || way == COLUMN_W);
                CHECK(last_picture()->x == g.objects[PLAYER].x * COLUMN_W);
            }
        }
    }
}

static uint32_t slowest_response(unsigned fps, unsigned refresh, uint8_t key)
{
    uint32_t slowest = 0;
    for (uint32_t delay = 0; delay <= 105; delay += 3) {
        start(true);
        set_rate(fps, refresh);
        down(SETTLED, delay, key);
        play(SETTLED + 4);
        for (int i = 0; i < picture_count; i++) {
            bool moved = pictures[i].x != START_X * COLUMN_W || pictures[i].y != PLAYER_Y;
            if (pictures[i].time >= press_time && moved) {
                uint32_t took = pictures[i].time - press_time;
                slowest = took > slowest ? took : slowest;
                break;
            }
        }
    }
    return slowest;
}

static void test_response(void)
{
    printf("slowest response: walk %u, jump %u; at 60 on 60 Hz %u, %u; at 30 on 60 Hz %u, %u ms\n",
           slowest_response(250, 0, SCAN_RIGHT), slowest_response(250, 0, SCAN_UP),
           slowest_response(60, 60, SCAN_RIGHT), slowest_response(60, 60, SCAN_UP),
           slowest_response(30, 60, SCAN_RIGHT), slowest_response(30, 60, SCAN_UP));
    CHECK(slowest_response(250, 0, SCAN_RIGHT) <= 30);
    CHECK(slowest_response(250, 0, SCAN_UP) <= 30);
}

/* Walking at 30 on 60 Hz: every picture stays for two refreshes and brings 2 or 3 pixels. */
static void test_even_walk(void)
{
    start(true);
    set_rate(30, 60);
    down(SETTLED, 0, SCAN_RIGHT);
    play(SETTLED + 11);
    int same = 0;
    int runs = 0;
    for (int i = 1; i < picture_count; i++) {
        if (pictures[i - 1].update <= SETTLED + 1 || pictures[i].x >= 14 * COLUMN_W) {
            continue;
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

static void jump(bool quick, uint32_t held, int *height, int *updates)
{
    start(quick);
    g.smooth = quick;
    down(SETTLED, 0, SCAN_RIGHT);
    down(SETTLED + 2, 0, SCAN_UP);
    up(SETTLED + 2, held, SCAN_UP);
    play(SETTLED + 25);
    int top = PLAYER_Y;
    const struct picture *first = NULL;
    const struct picture *last = NULL;
    for (int i = 0; i < picture_count; i++) {
        top = pictures[i].y < top ? pictures[i].y : top;
        if (pictures[i].y != PLAYER_Y && pictures[i].update >= SETTLED) {
            first = first == NULL ? &pictures[i] : first;
            last = &pictures[i];
        }
    }
    *height = PLAYER_Y - top;
    *updates = first != NULL ? (int)(last->time - first->time + 55) / 110 : 0;
}

static void test_jumps(void)
{
    static const uint32_t holds[] = {150, 400, 1300};
    for (int i = 0; i < 3; i++) {
        int height[2], updates[2];
        jump(false, holds[i], &height[0], &updates[0]);
        jump(true, holds[i], &height[1], &updates[1]);
        printf("jump held %u ms: original %d pixels, %d updates; fast %d pixels, %d updates\n", holds[i], height[0],
               updates[0], height[1], updates[1]);
        CHECK(abs(height[0] - height[1]) <= 8 && abs(updates[0] - updates[1]) <= 3);
    }
}

/* A hole as wide as the player catches whoever walks, as in the original. */
static void test_narrow_gap(void)
{
    for (int quick = 0; quick < 2; quick++) {
        for (uint32_t delay = 0; delay <= 100; delay += 20) {
            start(quick != 0);
            g.map.tiles[6][FLOOR_ROW] = 0;
            for (int row = FLOOR_ROW + 1; row < MAP_ROWS; row++) {
                g.map.tiles[5][row] = g.map.tiles[7][row] = 1; /* a shaft */
            }
            down(SETTLED, delay, SCAN_RIGHT);
            play(SETTLED + 14);
            CHECK(g.objects[PLAYER].y > PLAYER_Y + 10);
            CHECK(g.objects[PLAYER].x == 12);
        }
    }
}

static void test_wall(void)
{
    start(true);
    g.map.tiles[6][FLOOR_ROW - 1] = 1;
    down(SETTLED, 0, SCAN_RIGHT);
    play(SETTLED + 16);
    CHECK(last_picture()->x == 10 * COLUMN_W && g.objects[PLAYER].x == 10 && g.quick.beside == 0);
}

/* F9 at any moment of a walk with a jump: no leap on the screen, and the original goes on from a whole column. */
static void test_switching(void)
{
    for (uint32_t delay = 0; delay <= 800; delay += 35) {
        start(true);
        down(SETTLED, 0, SCAN_RIGHT);
        down(SETTLED, 60, SCAN_UP);
        down(SETTLED, 100 + delay, SCAN_F9);
        up(SETTLED, 110 + delay, SCAN_F9);
        play(SETTLED + 11);
        CHECK(g.original && !g.quick.running && g.quick.beside == 0);
        for (int i = 1; i < picture_count; i++) {
            CHECK(abs(pictures[i].x - pictures[i - 1].x) <= 12);
            CHECK(abs(pictures[i].y - pictures[i - 1].y) <= 16);
        }

        start(true);
        g.original = true;
        down(SETTLED, 0, SCAN_RIGHT);
        down(SETTLED, 60, SCAN_UP);
        down(SETTLED, 100 + delay, SCAN_F9);
        play(SETTLED + 11);
        CHECK(!g.original && g.quick.running);
    }
}

/* Fast movement alone: no sliding, but the player's steps of two pixels show. F8 and F7 switch one thing each. */
static void test_without_smooth_motion(void)
{
    start(true);
    g.smooth = false;
    down(SETTLED, 0, SCAN_RIGHT);
    up(SETTLED + 3, 0, SCAN_RIGHT);
    down(SETTLED + 5, 0, SCAN_F8);
    down(SETTLED + 6, 0, SCAN_F7);
    play(SETTLED + 9);
    int steps = 0;
    for (int i = 1; i < picture_count; i++) {
        int step = pictures[i].x - pictures[i - 1].x;
        CHECK(step == 0 || step == 2);
        steps += step != 0;
    }
    CHECK(steps >= 12);
    CHECK(g.smooth && !g.quick.on && !g.quick.running && !g.original);
}

/* The last room was wider, and its camera stood further to the right than this one's can. */
static void test_entering_a_narrow_room(void)
{
    start(true);
    g.scroll_x = 150;
    play(SETTLED);
    for (int i = 0; i < picture_count; i++) {
        CHECK(pictures[i].x == START_X * COLUMN_W);
    }
    CHECK(picture_count > 0 && g.quick.running);
}

/* F6 in a walk, on a 60 Hz display: more pictures from then on, and no leap. */
static void test_faster_pictures(void)
{
    start(true);
    set_rate(30, 60);
    down(SETTLED, 0, SCAN_RIGHT);
    down(SETTLED + 5, 40, SCAN_F6);
    play(SETTLED + 10);
    int slow = 0;
    int fast = 0;
    for (int i = 1; i < picture_count; i++) {
        int step = pictures[i].x - pictures[i - 1].x;
        CHECK(step >= 0 && step <= 5);
        slow += step != 0 && pictures[i].update >= SETTLED + 2 && pictures[i].update < SETTLED + 5;
        fast += step != 0 && pictures[i].update >= SETTLED + 6 && pictures[i].update < SETTLED + 9;
    }
    CHECK(slow >= 9 && slow <= 11 && fast >= 18 && fast <= 21);
}

static bool touches(int column, int beside, uint8_t coll_class)
{
    enum { THING_X = 8 };

    start(true);
    g.quick.running = true;
    g.quick.beside = (int8_t)beside;
    g.objects[PLAYER].x = (int16_t)column;
    obj_spawn(&g, THING_X, PLAYER_Y, ITEM_RUBY, SPRITE_ITEM, KIND_ITEM, 1);
    g.objects[2].coll_class = coll_class;
    coll_build_object_blocks(&g);
    return coll_class == CLASS_DEADLY ? coll_player_touches_deadly(&g) : coll_find_touched_enemy_or_item(&g) == 2;
}

static void test_touching_by_pixels(void)
{
    static const uint8_t classes[] = {CLASS_ITEM, CLASS_ENEMY, CLASS_DEADLY};
    for (int i = 0; i < 3; i++) {
        CHECK(!touches(6, 0, classes[i]) && !touches(6, -4, classes[i]));
        CHECK(touches(6, 2, classes[i]));
        CHECK(!touches(10, 0, classes[i]) && !touches(10, 2, classes[i]));
        CHECK(touches(10, -2, classes[i]));
        CHECK(!touches(7, 0, CLASS_DOOR));
    }
}

static void test_item_counts_once(void)
{
    for (uint32_t delay = 0; delay <= 100; delay += 20) {
        start(true);
        obj_spawn(&g, 8, PLAYER_Y, ITEM_RUBY, SPRITE_ITEM, KIND_ITEM, 1);
        g.objects[2].persistent = true;
        down(SETTLED, delay, SCAN_RIGHT);
        play(SETTLED + 14);
        CHECK(g.score == 1000 && g.object_count == 1);
    }
}

int main(void)
{
    test_entering_a_narrow_room();
    test_taps();
    test_response();
    test_even_walk();
    test_jumps();
    test_narrow_gap();
    test_wall();
    test_switching();
    test_without_smooth_motion();
    test_faster_pictures();
    test_touching_by_pixels();
    test_item_counts_once();
    return check_result();
}
