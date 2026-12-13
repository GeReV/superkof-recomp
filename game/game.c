#include "game/game.h"

#include <stdlib.h>
#include <string.h>

#include "game/ahead.h"
#include "game/hud.h"
#include "game/level_data.h"
#include "game/motion.h"
#include "game/object.h"
#include "game/room.h"
#include "game/screens.h"
#include "game/setup.h"
#include "game/sound.h"
#include "game/title.h"
#include "host/host.h"

/* game_QuitToDos, EMONKEY 1000:0924 */
void game_quit(const struct game *g)
{
    ahead_leave(g);
    exit(0);
}

/* What a new game starts with, after the last one's score has found its place. */
static void show_lobby(struct game *g)
{
    hud_refill_energy_bar(g);

    int rank = scores_rank(g->scores, g->score);
    if (rank != NO_RANK) {
        hs_enter_name(g, rank);
    }

    sound_play_tune(g, TUNE_TITLE);
    g->frame_counter = 0;
    g->score = 0;
    g->entry_x = 64;
    g->entry_y = 50;
    g->entry_frame = 1;
    g->entry_mode = ENTER_AT_POSITION;

    hud_set_lives(g, MAX_LIVES);
    for (int i = 1; i <= PRESENT_FLAGS; i++) {
        g->present[i] = true;
    }
    memset(g->item_flags, 0, sizeof g->item_flags);
    hud_clear_item_box(g);
    g->follower_on = false;
    g->super_jump_timer = 0;
    g->invincible_timer = 0;

    attract_run_title_loop(g);
}

static void place_player_at_entry(struct game *g)
{
    struct object *player = &g->objects[PLAYER];

    if (g->entry_mode == ENTER_FROM_RIGHT || g->entry_mode == ENTER_FROM_LEFT) {
        g->entry_x = (uint16_t)(g->entry_mode == ENTER_FROM_RIGHT ? g->map.width * 2 - 3 : 1);
        g->entry_y = (uint16_t)player->y;
        g->entry_frame = player->frame;
    }
    player->x = (int16_t)g->entry_x;
    player->y = (int16_t)g->entry_y;
    player->frame = g->entry_frame;
}

static void take_life_if_dead(struct game *g)
{
    if (g->objects[PLAYER].hp != 0) {
        return;
    }
    hud_lose_life(g);
    hud_refill_energy_bar(g);
    if (g->super_jump_timer > 0) {
        hud_erase_item_on_page(g, 1, 0, 1);
        hud_erase_item_on_page(g, 1, 0, 0);
        g->super_jump_timer = 0;
    }
    if (g->invincible_timer > 0) {
        hud_erase_item_on_page(g, 0, 1, 1);
        hud_erase_item_on_page(g, 0, 1, 0);
        g->invincible_timer = 0;
    }
}

/* From the lobby until the last life is gone. */
static void play_one_game(struct game *g)
{
    enum { SPRITE_PLAYER = 1, LAST_MAP_LEVEL = 16 };

    g->level = 1;
    g->object_count = 0;
    obj_spawn(g, 5, 80, 1, SPRITE_PLAYER, KIND_PLAYER, FULL_ENERGY);
    do {
        g->score_changed = true;
        lvl_setup_level(g);
        if (g->level == 1) {
            show_lobby(g);
        }
        place_player_at_entry(g);
        g->scroll_in_next = true;
        render_set_draw_page(&g->renderer, 0);
        render_show_page(&g->renderer, 0);
        game_play_room(g);
        take_life_if_dead(g);
        g->objects[PLAYER].kind = KIND_PLAYER;
        if (g->level > 1 && g->level <= LAST_MAP_LEVEL) {
            scr_show_picture_wait_key(g, PICTURE_MAP, true);
        }
    } while (g->lives != 0);
}

/* The main program, EMONKEY 1000:73d3 */
void game_run(const struct assets *assets, const struct game_options *options)
{
    static struct game state; /* too large for a DOS stack */
    struct game *g = &state;

    memset(g, 0, sizeof *g);
    g->assets = assets;
    g->random_seed = options->seed;
    g->score_path = options->score_path;
    g->key_repeat = options->key_repeat;
    g->original = options->original;
    g->smooth = options->smooth;
    g->quick.on = options->quick;
    motion_show_mode(g);
    g->hooks = options->hooks;
    unsigned fps = options->fps != 0 ? options->fps : DEFAULT_FPS;
    pacer_start(&g->motion.pacer, fps, host_set_frame_rate(fps), host_time_ms());
    g->sound_on = true;
    g->next_life_score = 10000; /* never set back: a second game has to beat the first one's */

    render_init(&g->renderer);
    hud_draw_screen_layout(&g->renderer);
    scores_load(g->scores, g->score_path);
    for (;;) {
        play_one_game(g);
    }
}
