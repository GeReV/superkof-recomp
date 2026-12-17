/* trace_main: play a key script on the C game and record its state after every update.
 *
 *   trace_main [--smooth | --quick | --switch SEED] SCRIPT ASSETS OUT_DIR [SCORE_FILE]
 *
 * Writes OUT_DIR/STATE.BIN and OUT_DIR/PIX.BIN in the form tools/trace_format.py describes. The game saves its scores
 * in SCORE_FILE, by default OUT_DIR/SCORE.DAT. Scripts are the same as for tools/pascal_trace.
 * With --smooth it also draws pictures between the updates, and checks that each slide ends on the classic picture. And
 * it looks ahead before each update, and checks that this shows what the update then draws and changes nothing.
 * --quick plays with every improvement and compares nothing. --switch also presses F6, F8 and F9 at random moments, and
 * checks that the player and the modes stay sound; SEED 0 only goes to the improved game and back before the script's
 * first key.
 * Exit: 0 the script's end was reached, 1 error, 2 usage, 4 the game waited for ever, 5 a check failed. */
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/ahead.h"
#include "game/hud.h"
#include "game/level_data.h"
#include "game/tunes.h"
#include "game/wait.h"
#include "host/headless/host_headless.h"

enum {
    RECORD_SIZE = 531,
    PARALLAX_SLOTS = 5,
    WAIT_QUEUE_SIZE = 64
};

typedef struct command {
    unsigned update;
    char name;
    int a, b, c;
} command_t;

typedef struct runner {
    FILE *script, *state, *pixels;
    unsigned update;
    command_t next;
    bool has_next;
    uint8_t answers[WAIT_QUEUE_SIZE]; /* to key waits */
    unsigned answer_read, answer_write;
    bool smooth;
    unsigned room_updates, slides;

    bool switching;
    uint32_t switch_seed;
    const game_t *played;
    bool moved_by_script;      /* so the player may leap */
    unsigned original_updates; /* in a row */
    bool had_place;            /* the player was alive and in this level at the last picture: */
    uint8_t last_level;
    bool died;
    int last_x;
    unsigned last_update;

    const game_t *game; /* waits for an update in a room, and has not looked ahead yet */
    bool looked, saw;        /* looked ahead; there was something to see */
    bool waited;             /* the update waited for a key: looking ahead gives up there */
    uint8_t seen[SCREEN_W * SCREEN_H];
} runner_t;

static runner_t runner_state;

typedef struct record {
    uint8_t bytes[RECORD_SIZE];
    size_t size;
} record_t;

static void put(record_t *record, uint32_t value, int size)
{
    for (int i = 0; i < size; i++) {
        record->bytes[record->size++] = (uint8_t)(value >> (8 * i));
    }
}

static void put_object(record_t *r, const object_t *o)
{
    put(r, (uint32_t)o->x, 2);
    put(r, (uint32_t)o->y, 2);
    put(r, o->aux, 1);
    put(r, o->hp, 1);
    put(r, o->ground_block, 1);
    put(r, o->sprite, 1);
    put(r, o->frame, 1);
    put(r, (uint32_t)o->saved_dx, 1);
    put(r, (uint32_t)o->saved_dy, 1);
    put(r, (uint32_t)o->dx, 1);
    put(r, (uint32_t)o->dy, 1);
    put(r, (uint32_t)o->base_y, 2);
    put(r, (uint32_t)o->kind, 1);
    put(r, o->persistent, 1);
    put(r, o->coll_class, 1);
    put(r, o->ground_class, 1);
}

/* The original's variables from game_EntryX on. Zeros stand for those the C game does not have. */
static void put_variables(record_t *r, const game_t *g)
{
    put(r, g->entry_x, 2);
    put(r, g->entry_y, 2);
    put(r, (uint32_t)g->map.width, 2);
    put(r, 0, 4);
    put(r, 0, 4);
    put(r, (uint32_t)g->scroll_x, 2);
    put(r, 0, 4);
    put(r, g->frame_counter, 2);
    put(r, g->end_countdown, 1);
    put(r, g->invincible_timer, 1);
    put(r, g->super_jump_timer, 1);
    put(r, g->shot_count, 1);
    put(r, 0, 2);
    put(r, g->last_key, 1);
    put(r, g->object_count, 1);
    put(r, g->sound_queue_count, 1);
    put(r, g->parallax_count, 1);
    put(r, g->entry_mode, 1);
    put(r, g->lives, 1);
    put(r, g->entry_frame, 1);
    put(r, g->spawn_rate, 1);
    put(r, 0, 1);
    put(r, g->trail_slot, 1);
    put(r, 0, 1);
    put(r, g->level, 1);
    for (int i = 0; i < SOUND_QUEUE_SIZE; i++) {
        put(r, g->sound_queue[i], 1);
    }
    put(r, g->help_request, 1);
    put(r, g->score_changed, 1);
    put(r, g->scroll_in_next, 1);
    put(r, 0, 1);
    put(r, (uint32_t)g->score, 4);
    put(r, (uint32_t)g->next_life_score, 4);
    for (int i = 1; i <= PRESENT_FLAGS; i++) {
        put(r, g->present[i], 1);
    }
    put(r, 0, 1);
    for (int i = 0; i < ITEM_SLOT_COUNT; i++) {
        put(r, g->item_flags[i], 1);
    }
}

static void write_state(runner_t *runner, const game_t *g, game_place_t place)
{
    record_t r = {{0}, 0};

    put(&r, (uint32_t)place, 1);
    for (int i = 0; i < OBJECT_SLOTS; i++) {
        put_object(&r, &g->objects[i]);
    }
    for (int i = 0; i < PARALLAX_SLOTS; i++) {
        put(&r, (uint32_t)g->parallax[i].x, 2);
        put(&r, (uint32_t)g->parallax[i].y, 2);
        put(&r, (uint32_t)g->parallax[i].base_x, 2);
        put(&r, g->parallax[i].sprite, 1);
    }
    for (int i = 0; i < MAX_SHOTS; i++) {
        put(&r, (uint32_t)g->shots[i].x, 2);
        put(&r, (uint32_t)g->shots[i].y, 2);
        put(&r, g->shots[i].image, 1);
        put(&r, (uint32_t)g->shots[i].dy, 1);
        put(&r, (uint32_t)g->shots[i].dx, 1);
    }
    put_variables(&r, g);
    put(&r, g->random_seed, 4);
    put(&r, g->renderer.draw_page, 1);
    put(&r, g->renderer.shown_page, 1);
    put(&r, g->sound_on, 1);
    put(&r, g->sound.tune_playing ? (uint32_t)tune_note_count((tune_t)g->sound.tune) : 0, 1);
    if (r.size != RECORD_SIZE) {
        fprintf(stderr, "trace_main: the record has %lu bytes\n", (unsigned long)r.size);
        exit(1);
    }
    fwrite(r.bytes, 1, r.size, runner->state);
}

/* Whether strtol's or strtoul's number fits; where long is as wide as int, it always does. */
static bool fits_int(long value)
{
#if LONG_MAX > INT_MAX
    return value >= INT_MIN && value <= INT_MAX;
#else
    (void)value;
    return true;
#endif
}

static bool fits_unsigned(unsigned long value)
{
#if ULONG_MAX > UINT_MAX
    return value <= UINT_MAX;
#else
    (void)value;
    return true;
#endif
}

/* A line of a key script: UPDATE NAME and up to three numbers. False for any other line, such as a comment. */
static bool parse_command(const char *line, command_t *command)
{
    char *end;

    errno = 0;
    unsigned long update = strtoul(line, &end, 10);
    if (end == line || errno != 0 || !fits_unsigned(update)) {
        return false;
    }

    const char *at = end;
    while (isspace((unsigned char)*at)) {
        at++;
    }

    if (*at == '\0') {
        return false;
    }

    command->update = (unsigned)update;
    command->name = *at++;
    int values[3] = {0, 0, 0};
    for (size_t i = 0; i < sizeof values / sizeof values[0]; i++) {
        long value = strtol(at, &end, 10);
        if (end == at || errno != 0 || !fits_int(value)) {
            break;
        }

        values[i] = (int)value;
        at = end;
    }
    command->a = values[0];
    command->b = values[1];
    command->c = values[2];
    return true;
}

static void read_command(runner_t *runner)
{
    char line[100];

    runner->has_next = false;
    while (fgets(line, sizeof line, runner->script) != NULL) {
        if (parse_command(line, &runner->next)) {
            runner->has_next = true;
            return;
        }
    }
}

/* The first line of a key script: the random seed. */
static bool read_seed(FILE *script, unsigned long *seed)
{
    char line[100];
    char *end;

    if (fgets(line, sizeof line, script) == NULL) {
        return false;
    }

    errno = 0;
    *seed = strtoul(line, &end, 10);
    return end != line && errno == 0;
}

/* Closes the trace and ends the program: it never returns. */
static void finish(runner_t *runner)
{
    bool failed = ferror(runner->state) || ferror(runner->pixels);
    failed |= fclose(runner->state) != 0;
    failed |= fclose(runner->pixels) != 0;
    if (failed) {
        fprintf(stderr, "trace_main: cannot write the trace\n");
    }
    if (runner->smooth && runner->room_updates > 3 && runner->slides == 0) {
        fprintf(stderr, "trace_main: nothing ever slid\n");
        exit(5);
    }
    exit(failed ? 1 : 0);
}

static void give_item(game_t *g, int item)
{
    /* clang-format off */
    static const struct {
        int item, col, row;
    } places[] = {{ITEM_RING, 0, 1}, {ITEM_FIREBALL, 0, 0}, {ITEM_BOOTS, 1, 0},
                  {ITEM_SCROLL, 2, 0}, {ITEM_KEY, 1, 1},    {ITEM_MONKEY, 2, 1}};

    /* clang-format on */
    for (size_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        if (places[i].item == item) {
            hud_add_item(g, (item_t)item, places[i].col, places[i].row);
        }
    }
}

static void dump_page(runner_t *runner, const game_t *g)
{
    fwrite(render_shown_pixels(&g->renderer), 1, (size_t)SCREEN_W * SCREEN_H, runner->pixels);
}

static void set_value(game_t *g, int what, int b, int c)
{
    switch (what) {
    case 1:
        hud_set_lives(g, (uint8_t)b);
        break;
    case 2:
        g->score = b;
        g->score_changed = true;
        break;
    case 3:
        g->objects[b].hp = (uint8_t)c;
        break;
    case 4:
        give_item(g, b);
        break;
    case 5:
        g->present[b] = c != 0;
        break;
    case 6:
        g->spawn_rate = (uint8_t)b;
        break;
    case 7:
        g->invincible_timer = (uint8_t)b;
        break;
    case 8:
        g->super_jump_timer = (uint8_t)b;
        break;
    default:
        break;
    }
}

/* Returns true if the room must be left. */
static bool run_command(runner_t *runner, game_t *g, const command_t *command)
{
    /* Before the switch: finish() ends the program, and a statement after it would be unreachable (MSVC C4702). */
    if (command->name == 'E') {
        finish(runner);
    }
    switch (command->name) {
    case 'D':
        headless_push(HOST_EVENT_KEY_DOWN, (uint8_t)command->a, 0);
        return false;
    case 'U':
        headless_push(HOST_EVENT_KEY_UP, (uint8_t)command->a, 0);
        return false;
    case 'W':
        runner->answers[runner->answer_write++ % WAIT_QUEUE_SIZE] = (uint8_t)command->a;
        return false;
    case 'G':
        runner->moved_by_script = true;
        g->level = (uint8_t)command->a;
        g->entry_x = (uint16_t)command->b;
        g->entry_y = (uint16_t)command->c;
        g->entry_frame = 1;
        g->entry_mode = ENTER_AT_POSITION;
        return true;
    case 'S':
        runner->moved_by_script = true;
        set_value(g, command->a, command->b, command->c);
        return false;
    case 'P':
        dump_page(runner, g);
        return false;
    default:
        fprintf(stderr, "trace_main: unknown command %c\n", command->name);
        exit(1);
    }
}

static int right_edge(const scene_sprite_t *sprite)
{
    return sprite->x + sprite->offset_x + sprite->frame->draw_dx + sprite->frame->view.width;
}

/* A sprite whose left edge moves while its right edge stays has changed its size, not its place. It must not slide.
 * The clouds look like that but do travel: their second frame is the first one, moved 4 pixels within its picture. */
static void check_sizes(const runner_t *runner, const scene_t *before, const scene_t *now)
{
    for (int i = 0; i < now->count; i++) {
        for (int j = 0; j < before->count; j++) {
            const scene_sprite_t *a = &before->sprites[j];
            const scene_sprite_t *b = &now->sprites[i];
            if (b->id >= ID_FIRST_FREE && a->id == b->id && a->x != b->x && right_edge(a) == right_edge(b)) {
                fprintf(stderr, "trace_main: update %u: sprite %u slides from x %d to %d but only its size changed\n",
                        runner->update, (unsigned)b->id, (int)a->x, (int)b->x);
                exit(5);
            }
        }
    }
}

/* Called when the first picture of a wait is shown: the script's keys have arrived by then. */
static void look_ahead(void)
{
    static game_t before;
    static renderer_t renderer;
    static slide_t still;
    runner_t *runner = &runner_state;
    const game_t *g = runner->game;

    runner->game = NULL;
    if (g == NULL || g->scroll_in_next) {
        return;
    }
    memcpy(&before, g, sizeof before);
    const scene_t *scene = ahead_scene(g);
    /* NOLINTNEXTLINE(bugprone-suspicious-memory-comparison,cert-exp42-c,cert-flp37-c): memcpy made both, padding too */
    if (memcmp(&before, g, sizeof before) != 0) {
        fprintf(stderr, "trace_main: update %u: looking ahead changed the game\n", runner->update);
        exit(5);
    }
    runner->looked = true;
    runner->saw = scene != NULL;
    runner->waited = false;
    if (scene != NULL) {
        slide_stay(&still, scene);
        renderer = g->renderer;
        memcpy(runner->seen, scene_compose(&still, &renderer, SLIDE_END), sizeof runner->seen);
    }
}

/* What looking ahead showed must be what the update drew. An update without a scene has nothing to compare. */
static void check_ahead(runner_t *runner, const game_t *g, game_place_t place)
{
    bool looked = runner->looked;

    runner->looked = false;
    if (!looked || place != PLACE_ROOM || scene_count(&g->scenes) == 0) {
        return;
    }
    if (!runner->saw && runner->waited) {
        return;
    }
    if (!runner->saw) {
        fprintf(stderr, "trace_main: update %u: looking ahead showed nothing\n", runner->update);
        exit(5);
    }
    const uint8_t *shown = render_shown_pixels(&g->renderer);
    for (int y = PLAYFIELD_Y; y < PLAYFIELD_Y + PLAYFIELD_H; y++) {
        int at = y * SCREEN_W + PLAYFIELD_X;
        if (memcmp(runner->seen + at, shown + at, PLAYFIELD_W) != 0) {
            fprintf(stderr, "trace_main: update %u: looking ahead showed something else in row %d\n", runner->update,
                    y);
            exit(5);
        }
    }
}

/* The shown page and the end of the slide to it must be the same picture. */
static void check_slide(runner_t *runner, game_t *g)
{
    static const int steps[] = {0, SLIDE_END / 3, SLIDE_END * 2 / 3, SLIDE_END};
    const uint8_t *shown = render_shown_pixels(&g->renderer);
    const uint8_t *picture = shown;
    static slide_t slide;
    static renderer_t renderer; /* a copy: the game may show its composed page again */

    runner->room_updates++;
    if (scene_count(&g->scenes) == 0) {
        return;
    }
    const scene_t *now = scene_finished(&g->scenes, 0);
    const scene_t *before = now;
    if (scene_count(&g->scenes) == 2) {
        runner->slides++;
        before = scene_finished(&g->scenes, 1);
        check_sizes(runner, before, now);
    }
    slide_stay(&slide, before);
    slide_turn(&slide, SLIDE_END, before, now);
    renderer = g->renderer;
    for (int i = 0; i < 4; i++) {
        picture = scene_compose(&slide, &renderer, steps[i]);
    }
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        if (picture[i] != shown[i]) {
            fprintf(stderr, "trace_main: update %u: the slide ends with colour %d instead of %d at x %d, y %d\n",
                    runner->update, picture[i], shown[i], i % SCREEN_W, i / SCREEN_W);
            exit(5);
        }
    }
}

static void switching_fails(const runner_t *runner, const char *what)
{
    const game_t *g = runner->played;
    fprintf(stderr, "trace_main: update %u, level %d: %s, from %d to column %d and %d pixels\n", runner->update,
            g->level, what, runner->last_x, g->objects[PLAYER].x, g->quick.beside);
    exit(5);
}

/* At each picture. */
static void check_switching(void)
{
    runner_t *runner = &runner_state;
    /* Between two pictures there can be a step of the original for each update, and two of fast movement. */
    int max_way = (int)(runner->update - runner->last_update + 1) * COLUMN_W + 4;
    const game_t *g = runner->played;

    if (g == NULL) {
        return;
    }
    const object_t *player = &g->objects[PLAYER];
    runner->died = runner->died || player->kind == KIND_PLAYER_DEAD; /* lives again before the next room begins */
    bool has_place = !runner->died && player->kind == KIND_PLAYER && player->hp > 0 && !g->scroll_in_next;
    int x = player->x * COLUMN_W + g->quick.beside;
    if (has_place && runner->had_place && runner->last_level == g->level && !runner->moved_by_script &&
        abs(x - runner->last_x) > max_way) {
        switching_fails(runner, "the player leapt");
    }
    if (has_place && (x < -3 * COLUMN_W || x > (g->map.width * 2 + 1) * COLUMN_W)) {
        switching_fails(runner, "the player is outside the level");
    }
    if (has_place && g->original && runner->original_updates > 2 && (g->quick.running || g->quick.beside != 0)) {
        switching_fails(runner, "fast movement goes on in the original game");
    }
    runner->had_place = has_place;
    runner->last_level = g->level;
    runner->last_x = x;
    runner->last_update = runner->update;
}

static uint32_t switch_random(runner_t *runner, uint32_t range)
{
    runner->switch_seed = runner->switch_seed * 1103515245u + 12345u;
    return (runner->switch_seed >> 16) % range;
}

static void press_switch(uint8_t key, uint32_t delay)
{
    headless_push(HOST_EVENT_KEY_DOWN, key, delay);
    headless_push(HOST_EVENT_KEY_UP, key, 0);
}

static void switch_at_random(runner_t *runner, const game_t *g, game_place_t place)
{
    runner->played = place == PLACE_ROOM ? g : NULL;
    if (place != PLACE_ROOM || g->scroll_in_next) {
        runner->had_place = false; /* a room begins */
        runner->died = false;
    }
    runner->moved_by_script = false;
    runner->original_updates = g->original && place == PLACE_ROOM ? runner->original_updates + 1 : 0;
    if (runner->switch_seed == 0) {
        if (runner->update == 3 || runner->update == 6) {
            press_switch(SCAN_F9, 30);
        }
    } else if (switch_random(runner, 4) == 0) {
        static const uint8_t keys[] = {SCAN_F6, SCAN_F8, SCAN_F9};
        uint8_t key = keys[switch_random(runner, 3)];
        press_switch(key, switch_random(runner, 110));
    }
}

static bool before_update(game_t *g, game_place_t place, void *context)
{
    runner_t *runner = context;
    bool leave = false;

    write_state(runner, g, place);
    runner->update++;
    if (runner->switching) {
        switch_at_random(runner, g, place);
    }
    if (runner->smooth) {
        check_ahead(runner, g, place);
    }
    runner->game = NULL;
    if (runner->smooth && place == PLACE_ROOM) {
        check_slide(runner, g);
    }
    while (runner->has_next && runner->next.update == runner->update) {
        command_t command = runner->next;
        read_command(runner);
        leave |= run_command(runner, g, &command);
    }
    if (runner->smooth && place == PLACE_ROOM && !leave) {
        runner->game = g;
    }
    return leave;
}

/* Answers a key wait as the Pascal copy does: the key is read, but not held down. */
static void before_key_wait(game_t *g, void *context)
{
    runner_t *runner = context;
    uint8_t key = SCAN_ENTER;

    runner->waited = true;
    runner->played = NULL; /* a picture, perhaps between two rooms */
    if (keys_pending(&g->keys)) {
        return;
    }
    dump_page(runner, g);
    if (runner->answer_read != runner->answer_write) {
        key = runner->answers[runner->answer_read++ % WAIT_QUEUE_SIZE];
    }
    bool down = g->keys.down[key];
    keys_press(&g->keys, key);
    g->keys.down[key] = down;
}

static FILE *open_output(const char *folder, const char *name)
{
    char path[1000];
    snprintf(path, sizeof path, "%s/%s", folder, name);
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        fprintf(stderr, "trace_main: cannot write %s\n", path);
        exit(1);
    }
    return file;
}

int main(int argc, char **argv)
{
    runner_t *runner = &runner_state;
    static char score_path[1000];
    char error[300];
    unsigned long seed;

    if (argc > 1 && strcmp(argv[1], "--smooth") == 0) {
        runner->smooth = true;
        argc--;
        argv++;
    }
    bool quick = argc > 1 && strcmp(argv[1], "--quick") == 0; /* plays with every improvement; compares nothing */
    if (quick) {
        argc--;
        argv++;
    }
    if (argc > 2 && strcmp(argv[1], "--switch") == 0) {
        runner->switching = true;
        runner->switch_seed = (uint32_t)strtoul(argv[2], NULL, 10);
        argc -= 2;
        argv += 2;
    }
    if (argc != 4 && argc != 5) {
        fprintf(stderr, "usage: trace_main [--smooth | --quick | --switch SEED] SCRIPT ASSETS OUT_DIR [SCORE_FILE]\n");
        return 2;
    }
    runner->script = fopen(argv[1], "r");
    if (runner->script == NULL || !read_seed(runner->script, &seed)) {
        fprintf(stderr, "trace_main: cannot read %s\n", argv[1]);
        return 1;
    }
    const assets_t *assets = assets_load(argv[2], level_tile_set, error, sizeof error);
    if (assets == NULL || !game_check_assets(assets, error, sizeof error)) {
        fprintf(stderr, "trace_main: %s\n", error);
        return 1;
    }
    runner->state = open_output(argv[3], "STATE.BIN");
    runner->pixels = open_output(argv[3], "PIX.BIN");
    snprintf(score_path, sizeof score_path, argc == 5 ? "%s" : "%s/SCORE.DAT", argc == 5 ? argv[4] : argv[3]);
    read_command(runner);
    if (runner->smooth) {
        headless_on_present(look_ahead);
    }

    if (runner->switching) {
        headless_on_present(check_switching);
    }

    game_options_t options = {0};
    options.seed = (uint32_t)seed;
    options.score_path = score_path;
    options.smooth = runner->smooth || quick || runner->switching;
    options.quick = quick || runner->switching;
    options.original = runner->switching && runner->switch_seed == 0;
    options.hooks.context = runner;
    options.hooks.before_update = before_update;
    options.hooks.before_key_wait = before_key_wait;
    game_run(assets, &options);
    return 1;
}
