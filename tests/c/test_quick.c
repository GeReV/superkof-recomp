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

enum {
    FLOOR_ROW = 7,
    BODY_COLS = 2,
    BODY_ROWS = 19,
    PLAYER_Y = FLOOR_ROW * TILE_SIZE - BODY_ROWS
};

enum {
    START_X = 4,
    SETTLED = 6
};

enum {
    MAX_PICTURES = 4000,
    SPRITE_COMPANION = 32,
    SPRITE_ITEM = 16
};

enum {
    SPRITE_FOLLOWER = 0,
    FOLLOWER_COLOR = 5,
    FOLLOWER_LOWER = 3
};

typedef struct picture {
    uint32_t time;
    int x, y;
    int follower_x, follower_y; /* -1: not there */
    unsigned update;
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
static uint32_t press_time;
static void (*settled)(void); /* changes the room when everything has come to rest */

/* Finds the top left corner of what has this colour. It measures from the right edge: the follower comes from the left
 * and may cover the rest. */
static bool find_color(uint8_t color, int *found_x, int *found_y)
{
    const uint8_t *pixels = headless_last_pixels();

    for (int y = 0; y < PLAYFIELD_H; y++) {
        const uint8_t *row = pixels + (size_t)(PLAYFIELD_Y + y) * SCREEN_W + PLAYFIELD_X;
        for (int x = 0; x < PLAYFIELD_W; x++) {
            if (row[x] == color) {
                while (x + 1 < PLAYFIELD_W && row[x + 1] == color) {
                    x++;
                }
                *found_x = x - BODY_COLS * COLUMN_W + 1;
                *found_y = y;
                return true;
            }
        }
    }
    return false;
}

static void note_picture(void)
{
    picture_t picture = {0};

    if (picture_count == MAX_PICTURES || !find_color(FAKE_SPRITE_COLOR, &picture.x, &picture.y)) {
        return;
    }
    if (!find_color(FOLLOWER_COLOR, &picture.follower_x, &picture.follower_y)) {
        picture.follower_x = picture.follower_y = -1;
    }
    picture.time = host_time_ms();
    picture.update = update;
    pictures[picture_count++] = picture;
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
            press_time = host_time_ms() + presses[i].delay;
        }
    }
    if (update == SETTLED && settled != NULL) {
        settled();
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
    for (int f = 0; f < fake.sprites[SPRITE_FOLLOWER].frame_count; f++) {
        fake.sprites[SPRITE_FOLLOWER].frames[f] = fake_frame(FOLLOWER_COLOR, 2, 16);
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
    settled = NULL;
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

static const picture_t *last_picture(void)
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
/* One tap of RIGHT, pressed "at" ms into an update and held for "length" ms. */
static void tap(bool slow, uint32_t at, uint32_t length)
{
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

static void test_taps(void)
{
    for (int slow = 0; slow < 2; slow++) {
        for (uint32_t at = 0; at <= 100; at += 10) {
            for (uint32_t length = 5; length <= 250; length += 35) {
                tap(slow != 0, at, length);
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
    const picture_t *first = NULL;
    const picture_t *last = NULL;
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

/* Without smooth motion only the player moves in small steps. */
static void test_without_smooth_motion(void)
{
    start(true);
    g.smooth = false;
    down(SETTLED, 0, SCAN_RIGHT);
    up(SETTLED + 3, 0, SCAN_RIGHT);
    down(SETTLED + 5, 0, SCAN_F8);
    play(SETTLED + 9);
    int steps = 0;
    for (int i = 1; i < picture_count; i++) {
        int step = pictures[i].x - pictures[i - 1].x;
        CHECK(step == 0 || step == 2);
        steps += step != 0;
    }
    CHECK(steps >= 12);
    CHECK(g.smooth && g.quick.running && !g.original);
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
    enum {
        THING_X = 8
    };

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

static void start_with_follower(void)
{
    start(true);
    g.follower_on = true;
    g.objects[FOLLOWER].x = START_X;
    g.objects[FOLLOWER].y = PLAYER_Y + FOLLOWER_LOWER;
    g.objects[FOLLOWER].frame = 1;
}

static void test_follower_walks_evenly(void)
{
    start_with_follower();
    set_rate(30, 60);
    down(SETTLED, 0, SCAN_RIGHT);
    play(SETTLED + 10);
    int steps = 0;
    for (int i = 1; i < picture_count; i++) {
        int step = pictures[i].follower_x - pictures[i - 1].follower_x;
        if (pictures[i - 1].follower_x >= START_X * COLUMN_W + 4 && pictures[i].x < 14 * COLUMN_W && step != 0) {
            CHECK(step == 2 || step == 3);
            CHECK(abs(pictures[i].x - pictures[i].follower_x - 16) <= 2);
            steps++;
        }
    }
    CHECK(steps >= 15);
}

static void test_follower_takes_the_players_path(void)
{
    start_with_follower();
    down(SETTLED, 0, SCAN_RIGHT);
    down(SETTLED + 1, 0, SCAN_UP);
    up(SETTLED + 2, 0, SCAN_UP);
    up(SETTLED + 8, 30, SCAN_RIGHT);
    play(SETTLED + 20);
    int highest = PLAYER_Y;
    for (int i = 0; i < picture_count; i++) {
        bool seen = pictures[i].update < SETTLED;
        for (int j = 0; j <= i && !seen; j++) {
            seen = abs(pictures[j].x - pictures[i].follower_x) <= 2 &&
                   abs(pictures[j].y + FOLLOWER_LOWER - pictures[i].follower_y) <= 2;
        }
        CHECK(seen);
        highest = pictures[i].follower_y < highest ? pictures[i].follower_y : highest;
    }
    CHECK(highest < PLAYER_Y - 15);
    CHECK(last_picture()->follower_y == PLAYER_Y + FOLLOWER_LOWER); /* it lands, though the player stands still */
}

static void test_follower_after_switching(void)
{
    for (uint32_t delay = 0; delay < 110; delay += 20) {
        start_with_follower();
        down(SETTLED, 0, SCAN_RIGHT);
        down(SETTLED + 4, delay, SCAN_F9);
        up(SETTLED + 4, delay, SCAN_F9);
        down(SETTLED + 6, delay, SCAN_F9);
        play(SETTLED + 9);
        for (int i = 1; i < picture_count; i++) {
            CHECK(abs(pictures[i].follower_x - pictures[i - 1].follower_x) <= 16);
        }
    }
}

enum {
    PLATFORM_TILE = 2,
    LEDGE_TILES = 10,
    MAX_GAP = 8,
    MAX_UP = 3,
    FULL_JUMP = 36
};

static int lowest_y; /* of the player, in steps as the rules see them */
static int highest_y;

static void note_player(void)
{
    if (update > SETTLED) {
        lowest_y = g.objects[PLAYER].y > lowest_y ? g.objects[PLAYER].y : lowest_y;
        highest_y = g.objects[PLAYER].y < highest_y ? g.objects[PLAYER].y : highest_y;
    }
}

/* Like play, but only looks at the rules. */
static void run(unsigned updates)
{
    last_update = updates;
    lowest_y = 0;
    highest_y = 1000;
    headless_set_time_limit(host_time_ms() + 600000);
    headless_on_present(note_player);
    game_play_room(&g);
    headless_on_present(NULL);
}

/* A running jump from a ledge over a gap to a floor that is some tiles higher. Is there a moment that makes it? */
static bool can_reach(bool quick, int gap, int up_tiles)
{
    int row = FLOOR_ROW - up_tiles;

    for (unsigned at = 10; at <= 15; at++) {
        for (uint32_t delay = 0; delay <= 100; delay += 20) {
            start(quick);
            g.smooth = quick;
            set_rate(10, 0);
            for (int col = LEDGE_TILES; col < 30; col++) {
                g.map.tiles[col][FLOOR_ROW] = 0;
                g.map.tiles[col][row] = col >= LEDGE_TILES + gap;
            }
            down(SETTLED, 0, SCAN_RIGHT);
            down(SETTLED + at, delay, SCAN_UP);
            run(SETTLED + at + 17);
            if (g.objects[PLAYER].x / 2 >= LEDGE_TILES + gap && g.objects[PLAYER].y <= row * TILE_SIZE - BODY_ROWS) {
                return true;
            }
        }
    }
    return false;
}

static void test_reach(void)
{
    for (int up_tiles = 0; up_tiles <= MAX_UP; up_tiles++) {
        int widest[2] = {0, 0};
        for (int gap = 0; gap <= MAX_GAP; gap++) {
            for (int quick = 0; quick < 2; quick++) {
                if (can_reach(quick != 0, gap, up_tiles)) {
                    widest[quick] = gap + 1;
                }
            }
        }
        printf("widest gap to a floor %d tiles up: original %d, fast %d\n", up_tiles, widest[0] - 1, widest[1] - 1);
        CHECK(widest[1] >= widest[0] && widest[1] <= widest[0] + 1);
    }
}

static void test_platform_from_below(void)
{
    enum {
        PLATFORM_ROW = 5,
        ON_PLATFORM = PLATFORM_ROW * TILE_SIZE - BODY_ROWS
    };

    for (int quick = 0; quick < 2; quick++) {
        for (uint32_t delay = 0; delay <= 100; delay += 20) {
            start(quick != 0);
            fake.tile_sets[0].tiles[PLATFORM_TILE].attribute = CLASS_PLATFORM;
            for (int col = 0; col < 8; col++) {
                g.map.tiles[col][PLATFORM_ROW] = PLATFORM_TILE;
            }
            down(SETTLED, delay, SCAN_UP);
            up(SETTLED + 7, delay, SCAN_UP);
            run(SETTLED + 25);
            CHECK(g.objects[PLAYER].y == ON_PLATFORM && obj_is_on_ground(&g.objects[PLAYER]));
            CHECK(highest_y >= PLAYER_Y - FULL_JUMP);
        }
    }
}

static void test_walking_off(void)
{
    for (int quick = 0; quick < 2; quick++) {
        start(quick != 0);
        for (int col = 6; col < 30; col++) {
            g.map.tiles[col][FLOOR_ROW] = 0;
        }
        down(SETTLED, 0, SCAN_RIGHT);
        run(SETTLED + 14);
        CHECK(g.objects[PLAYER].y > PLAYER_Y + 10 && g.objects[PLAYER].x > 12);
    }
}

static int8_t falling_direction;

/* Two pixels of the body are over the last tile of a ledge, and the player is about to land there. */
static void fall_on_the_edge(void)
{
    g.objects[PLAYER].x = 12;
    g.objects[PLAYER].y = PLAYER_Y - 4;
    g.objects[PLAYER].dy = 2;
    g.quick.beside = -2;
    g.quick.direction = falling_direction;
}

static void test_landing_on_an_edge(void)
{
    for (falling_direction = -1; falling_direction <= 1; falling_direction += 2) {
        start(true);
        for (int col = 6; col < 30; col++) {
            g.map.tiles[col][FLOOR_ROW] = 0;
        }
        settled = fall_on_the_edge;
        run(SETTLED + 8);
        CHECK((g.objects[PLAYER].y == PLAYER_Y) == (falling_direction < 0));
        CHECK(g.quick.beside == 0);
    }
}

static void test_low_ceiling(void)
{
    enum {
        CEILING_ROW = 4,
        UNDER_CEILING = (CEILING_ROW + 1) * TILE_SIZE
    };

    for (int quick = 0; quick < 2; quick++) {
        start(quick != 0);
        for (int col = 0; col < 30; col++) {
            g.map.tiles[col][CEILING_ROW] = 1;
        }
        down(SETTLED, 0, SCAN_RIGHT);
        down(SETTLED + 1, 0, SCAN_UP);
        up(SETTLED + 3, 0, SCAN_UP);
        run(SETTLED + 14);
        CHECK(highest_y == UNDER_CEILING && g.objects[PLAYER].y == PLAYER_Y);
    }
}

enum {
    BLOCK_X = 8,
    BLOCK_Y = FLOOR_ROW * TILE_SIZE - 16,
    BLOCK_HP = 100
};

static int falling_x;

static void fall_on_a_monster(void)
{
    g.objects[PLAYER].x = (int16_t)((falling_x + 4) / COLUMN_W);
    g.quick.beside = (int8_t)(falling_x - g.objects[PLAYER].x * COLUMN_W);
    g.objects[PLAYER].y = BLOCK_Y - BODY_ROWS - 20;
    g.objects[PLAYER].dy = 2;
}

/* A monster that only stands there. */
static void add_block(int x)
{
    obj_spawn(&g, x, BLOCK_Y, 1, 29, KIND_BOUNCE_BLOCK, BLOCK_HP);
    g.objects[g.object_count].persistent = true;
}

static void test_stomp(void)
{
    for (falling_x = BLOCK_X * COLUMN_W - 18; falling_x <= BLOCK_X * COLUMN_W + 18; falling_x += 2) {
        bool hits = falling_x > BLOCK_X * COLUMN_W - 16 && falling_x < BLOCK_X * COLUMN_W + 16;
        start(true);
        add_block(BLOCK_X);
        settled = fall_on_a_monster;
        run(SETTLED + 9);
        CHECK(g.objects[2].hp == BLOCK_HP - (hits ? 2 : 0));
        CHECK(g.objects[PLAYER].hp == FULL_ENERGY);
        CHECK((lowest_y <= BLOCK_Y - BODY_ROWS) == hits);
    }
}

static void test_stomp_on_two(void)
{
    start(true);
    add_block(BLOCK_X);
    add_block(BLOCK_X + 2);
    falling_x = (BLOCK_X + 1) * COLUMN_W;
    settled = fall_on_a_monster;
    run(SETTLED + 9);
    CHECK(g.objects[2].hp + g.objects[3].hp == 2 * BLOCK_HP - 2 && g.objects[PLAYER].hp == FULL_ENERGY);
}

static void test_monster_runs_into_player(void)
{
    for (int quick = 0; quick < 2; quick++) {
        start(quick != 0);
        obj_spawn(&g, 12, BLOCK_Y, 3, 29, KIND_FAST_WALKER, 4);
        run(SETTLED + 20);
        CHECK(g.objects[PLAYER].hp == FULL_ENERGY - 3 && g.object_count == 1);
    }
}

/* The player runs to and fro; that must not show in how a monster moves. */
static void test_monsters_keep_pace(void)
{
    enum {
        SPRITE_WALKER = 29
    };

    start(true);
    for (int f = 0; f < fake.sprites[SPRITE_WALKER].frame_count; f++) {
        fake.sprites[SPRITE_WALKER].frames[f] = fake_frame(FOLLOWER_COLOR, 2, 16);
    }
    set_rate(30, 60);
    obj_spawn(&g, 24, BLOCK_Y, 3, SPRITE_WALKER, KIND_FAST_WALKER, 4);
    g.objects[2].persistent = true;
    for (unsigned i = 0; i < 3; i++) {
        down(SETTLED + 4 * i, 35 * i, SCAN_RIGHT);
        up(SETTLED + 4 * i + 1, 35 * i, SCAN_RIGHT);
        down(SETTLED + 4 * i + 2, 35 * i, SCAN_LEFT);
        up(SETTLED + 4 * i + 3, 35 * i, SCAN_LEFT);
    }
    play(SETTLED + 12);
    int steps = 0;
    for (int i = 1; i < picture_count; i++) {
        int step = pictures[i - 1].follower_x - pictures[i].follower_x;
        if (pictures[i].update >= SETTLED && pictures[i].follower_x >= 0 && step != 0) {
            CHECK(step == 2 || step == 3);
            steps++;
        }
    }
    CHECK(steps >= 20);
}

enum {
    SPRITE_WALKING_MONSTER = 29
};

/* How many steps a monster walking past makes in 10 updates, and the largest. */
static int monster_steps(bool smooth, int *largest)
{
    int steps = 0;

    start(true);
    g.smooth = smooth;
    for (int f = 0; f < fake.sprites[SPRITE_WALKING_MONSTER].frame_count; f++) {
        fake.sprites[SPRITE_WALKING_MONSTER].frames[f] = fake_frame(FOLLOWER_COLOR, 2, 16);
    }
    set_rate(30, 60);
    obj_spawn(&g, 24, BLOCK_Y, 3, SPRITE_WALKING_MONSTER, KIND_FAST_WALKER, 4);
    g.objects[2].persistent = true;
    play(SETTLED + 10);
    *largest = 0;
    for (int i = 1; i < picture_count; i++) {
        int step = pictures[i - 1].follower_x - pictures[i].follower_x;
        if (pictures[i].update >= SETTLED && pictures[i].follower_x >= 0 && step != 0) {
            steps++;
            *largest = step > *largest ? step : *largest;
        }
    }
    return steps;
}

static void test_smooth_motion_switch(void)
{
    int largest;

    CHECK(monster_steps(true, &largest) >= 25 && largest == 3);
    CHECK(monster_steps(false, &largest) <= 11 && largest == COLUMN_W);
}

static unsigned stall_at; /* the computer stops for a moment in this update */
static uint32_t stall_ms;

static void note_and_stall(void)
{
    if (update == stall_at) {
        stall_at = 0;
        headless_advance(stall_ms);
    }
}

/* Out of the room at either end, with fast movement coming on at any moment, or after a stop: never off the floor. */
/* Walks out of the room at one edge in the original game, with F9 pressed "at" ms in to switch to the improved one. */
static void leave_switching_at(bool right, uint32_t at)
{
    start(true);
    g.original = true;
    g.objects[PLAYER].x = right ? 54 : 4;
    down(SETTLED, 0, right ? SCAN_RIGHT : SCAN_LEFT);
    down(SETTLED, at, SCAN_F9);
    play(SETTLED + 30);
    CHECK(update < SETTLED + 30 && g.objects[PLAYER].y == PLAYER_Y);
}

/* Walks out of the room at one edge, while the computer stalls for stall_ms in update SETTLED + late. */
static void leave_with_a_stall(bool right, unsigned late)
{
    start(true);
    g.objects[PLAYER].x = right ? 54 : 4;
    down(SETTLED, 0, right ? SCAN_RIGHT : SCAN_LEFT);
    stall_at = SETTLED + late;
    last_update = SETTLED + 30;
    headless_set_time_limit(host_time_ms() + 600000);
    headless_on_present(note_and_stall);
    game_play_room(&g);
    headless_on_present(NULL);
    CHECK(update < SETTLED + 30 && g.objects[PLAYER].y == PLAYER_Y);
}

static void test_leaving_the_room(void)
{
    for (int right = 0; right < 2; right++) {
        for (uint32_t at = 0; at < 700; at += 7) {
            leave_switching_at(right != 0, at);
        }

        for (unsigned late = 1; late < 8; late++) {
            for (stall_ms = 120; stall_ms <= 320; stall_ms += 20) {
                leave_with_a_stall(right != 0, late);
            }
        }
    }
}

static int fall_height;

static void fall_from_height(void)
{
    fall_on_a_monster();
    g.objects[PLAYER].y = (int16_t)(BLOCK_Y - BODY_ROWS - fall_height);
}

/* The monster comes up as soon as it was hit, a little slower than the player. */
static void rise_after_hit(void)
{
    if (g.objects[2].hp == BLOCK_HP - 2 && g.objects[2].y == BLOCK_Y) {
        g.objects[2].y -= 6;
    }
}

static void test_no_hurt_after_a_stomp(void)
{
    for (fall_height = 10; fall_height <= 40; fall_height++) {
        start(true);
        add_block(BLOCK_X);
        falling_x = BLOCK_X * COLUMN_W;
        settled = fall_from_height;
        last_update = SETTLED + 7;
        headless_set_time_limit(host_time_ms() + 600000);
        headless_on_present(rise_after_hit);
        game_play_room(&g);
        headless_on_present(NULL);
        CHECK(g.objects[2].y == BLOCK_Y - 6 && g.objects[PLAYER].hp == FULL_ENERGY);
    }
}

enum {
    CEILING_TILE_ROW = 2,
    CEILING_BOTTOM = (CEILING_TILE_ROW + 1) * TILE_SIZE
};

static int headroom;

static void stand_on_a_monster(void)
{
    g.objects[PLAYER].x = BLOCK_X;
    g.objects[PLAYER].y = (int16_t)(CEILING_BOTTOM + headroom);
    g.objects[PLAYER].dy = 0;
}

/* Hit points a monster loses in 10 updates when there is little room above it. */
static int hits_under_ceiling(bool quick)
{
    start(quick);
    g.smooth = quick;
    for (int col = 0; col < 30; col++) {
        g.map.tiles[col][CEILING_TILE_ROW] = 1;
    }
    obj_spawn(&g, BLOCK_X, CEILING_BOTTOM + headroom + BODY_ROWS, 1, SPRITE_WALKING_MONSTER, KIND_BOUNCE_BLOCK,
              BLOCK_HP);
    g.objects[2].persistent = true;
    settled = stand_on_a_monster;
    run(SETTLED + 10);
    return BLOCK_HP - g.objects[2].hp;
}

static void test_stomping_under_a_ceiling(void)
{
    for (headroom = 0; headroom <= 16; headroom += 2) {
        int original = hits_under_ceiling(false);
        int fast = hits_under_ceiling(true);
        CHECK(abs(original - fast) <= 2);
    }
}

/* F9 in the air: the original game must not stand still for the landing on an old picture. */
static void test_f9_in_a_jump_with_sound(void)
{
    for (uint32_t at = 0; at < 1100; at += 2) {
        start(true);
        g.sound_on = true;
        down(SETTLED, 0, SCAN_RIGHT);
        down(SETTLED, 5, SCAN_UP);
        up(SETTLED, 60, SCAN_UP);
        down(SETTLED, 100 + at, SCAN_F9);
        play(SETTLED + 14);
        for (int i = 1; i < picture_count; i++) {
            CHECK(pictures[i].x >= pictures[i - 1].x);
        }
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
    test_follower_walks_evenly();
    test_follower_takes_the_players_path();
    test_follower_after_switching();
    test_reach();
    test_platform_from_below();
    test_walking_off();
    test_landing_on_an_edge();
    test_low_ceiling();
    test_stomp();
    test_stomp_on_two();
    test_monster_runs_into_player();
    test_monsters_keep_pace();
    test_smooth_motion_switch();
    test_leaving_the_room();
    test_no_hurt_after_a_stomp();
    test_stomping_under_a_ceiling();
    test_f9_in_a_jump_with_sound();
    return check_result();
}
