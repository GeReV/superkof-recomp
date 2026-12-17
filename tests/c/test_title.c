/* The walking scenes of the title: smooth in the improved game, in steps in the original. */
#include "game/title.h"

#include <stdlib.h>

#include "host/headless/host_headless.h"
#include "tests/c/check.h"
#include "tests/c/fake_assets.h"

enum {
    PLAYER_COLOR = 5,
    SPRITE_PLAYER = 1,
    FIRST_SCENE = 29 /* updates */,
    MAX_PICTURES = 2000
};

static game_t g;
static unsigned update, last_update;
static int places[MAX_PICTURES]; /* of the player, in the first scene */
static int place_count;
static uint32_t end_ms;
static unsigned switch_update; /* F9 is pressed a little after this one; 0: never */
static int without_title;      /* pictures that show the level */

static void note_player(void)
{
    without_title += headless_last_pixels()[PLAYFIELD_Y * SCREEN_W + PLAYFIELD_X + PLAYFIELD_W / 2] == FAKE_TILE_COLOR;

    const uint8_t *row = headless_last_pixels() + (size_t)(PLAYFIELD_Y + 111 + 4) * SCREEN_W + PLAYFIELD_X;

    for (int x = 0; x < PLAYFIELD_W && update < FIRST_SCENE && place_count < MAX_PICTURES; x++) {
        if (row[x] == PLAYER_COLOR) {
            places[place_count++] = x;
            return;
        }
    }
}

static bool before_update(game_t *game, game_place_t place, void *context)
{
    (void)context;
    CHECK(place == PLACE_TITLE);
    if (++update == last_update) {
        keys_press(&game->keys, SCAN_ENTER);
        end_ms = host_time_ms();
    }
    if (update == switch_update) {
        headless_push(HOST_EVENT_KEY_DOWN, SCAN_F9, 30);
    }
    return false;
}

/* Returns how many updates' time it took. */
static uint32_t show_title(bool smooth, bool original, unsigned updates)
{
    memset(&g, 0, sizeof g);
    make_fake_assets();
    for (int f = 0; f < fake.sprites[SPRITE_PLAYER].frame_count; f++) {
        fake.sprites[SPRITE_PLAYER].frames[f] = fake_frame(PLAYER_COLOR, 2, 19);
    }
    g.assets = &fake;
    g.level = 5; /* as after a game: a level is still there */
    g.tile_set = &fake.tile_sets[0];
    g.map = fake.levels[4];
    g.map.width = 30;
    g.object_count = 1;
    g.trail_slot = 1;
    g.objects[PLAYER].kind = KIND_PLAYER;
    g.smooth = smooth;
    g.original = original;
    g.quick.on = g.quick.running = true; /* as after a game */
    g.hooks.before_update = before_update;
    g.next_id = ID_FIRST_FREE;
    render_init(&g.renderer);
    headless_set_refresh_rate(60);
    pacer_start(&g.motion.pacer, 30, host_set_frame_rate(30), host_time_ms());
    headless_set_time_limit(host_time_ms() + 600000);
    update = 0;
    last_update = updates;
    place_count = without_title = 0;
    uint32_t start_ms = host_time_ms();
    headless_on_present(note_player);
    attract_run_title_loop(&g);
    headless_on_present(NULL);
    return (end_ms - start_ms) / 110;
}

static int largest_step(int *steps)
{
    int largest = 0;

    *steps = 0;
    for (int i = 1; i < place_count; i++) {
        int step = places[i] - places[i - 1];
        CHECK(step >= 0);
        *steps += step != 0;
        largest = step > largest ? step : largest;
    }
    return largest;
}

static void test_first_scene(void)
{
    int steps;

    show_title(true, false, 32);
    CHECK(largest_step(&steps) == 3 && steps > 60);
    show_title(false, false, 32);
    CHECK(largest_step(&steps) == COLUMN_W && steps <= 25);
    show_title(true, true, 32);
    CHECK(largest_step(&steps) == COLUMN_W && steps <= 25);
}

/* Between two steps too, a mode that begins shows the title and not a room. */
static void test_switching_the_mode(void)
{
    int steps;

    for (int original = 0; original < 2; original++) {
        switch_update = 10;
        show_title(true, original, 32);
        switch_update = 0;
        CHECK(g.original == !original && without_title == 0);
        CHECK(largest_step(&steps) <= COLUMN_W && steps > 25);
    }
}

/* All scenes, twice, take the same time either way. */
static void test_pace(void)
{
    uint32_t smooth = show_title(true, false, 500);
    uint32_t steps = show_title(false, true, 500);
    CHECK(abs((int)smooth - (int)steps) <= 1);
}

int main(void)
{
    test_first_scene();
    test_switching_the_mode();
    test_pace();
    return check_result();
}
