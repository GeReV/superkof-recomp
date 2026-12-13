#include "game/room.h"

#include "game/bosses.h"
#include "game/enemies.h"
#include "game/fixtures.h"
#include "game/hud.h"
#include "game/object.h"
#include "game/player.h"
#include "game/projectiles.h"
#include "game/quick.h"
#include "game/screens.h"
#include "game/sound.h"
#include "game/spawn.h"
#include "game/wait.h"

enum { SPRITE_PLAYER = 1, WINDOW_TILES = PLAYFIELD_COLS / 2, LOWEST_Y = 165 };

static void start_room(struct game *g)
{
    g->shot_count = 0;
    g->sound_queue_count = 0;
    p1_reset_follower_trail(g);
    g->help_request = false;
    g->end_countdown = 0;
    g->objects[PLAYER].sprite = SPRITE_PLAYER;
    scene_reset(&g->scenes);
    quick_reset(g);
}

static bool is_past_left_edge(const struct game *g)
{
    return g->objects[PLAYER].x <= -1 && g->level > 1;
}

static bool is_past_right_edge(const struct game *g)
{
    return g->objects[PLAYER].x >= g->map.width * 2 - 1 && g->level < LEVEL_COUNT;
}

bool game_is_room_left(const struct game *g)
{
    return is_past_left_edge(g) || is_past_right_edge(g);
}

/* Levels 2 to 20 form a row. Returns true if the player walked out of this one. */
static bool leave_at_edge(struct game *g)
{
    if (is_past_left_edge(g)) {
        g->entry_mode = ENTER_FROM_RIGHT;
        g->level--;
        return true;
    }
    if (is_past_right_edge(g)) {
        g->entry_mode = ENTER_FROM_LEFT;
        g->level++;
        return true;
    }
    return false;
}

/* The item's picture is erased on one page first, so it blinks until the time is up. */
static void run_item_timers(struct game *g)
{
    enum { BLINK_UPDATES = 20 };

    if (g->invincible_timer > 0) {
        g->invincible_timer--;
        if (g->invincible_timer == BLINK_UPDATES) {
            hud_erase_item_on_page(g, 0, 1, 0);
        }
        if (g->invincible_timer == 0) {
            hud_erase_item_on_page(g, 0, 1, 1);
            g->objects[PLAYER].sprite = SPRITE_PLAYER;
        }
    }
    if (g->super_jump_timer > 0) {
        g->super_jump_timer--;
        if (g->super_jump_timer == BLINK_UPDATES) {
            hud_erase_item_on_page(g, 1, 0, 0);
        }
        if (g->super_jump_timer == 0) {
            hud_erase_item_on_page(g, 1, 0, 1);
        }
    }
}

static void scroll_to_player(struct game *g)
{
    int x = g->objects[PLAYER].x;

    if (g->level == 20 && x > 50) {
        if (g->scroll_x < 50) {
            g->scroll_x++; /* slides over to the last boss */
        }
    } else if (x - g->scroll_x > 14) {
        g->scroll_x = (int16_t)(x - 14);
    } else if (x - 8 < g->scroll_x) {
        g->scroll_x = (int16_t)(x - 8);
    }
    if (g->scroll_x < 0) {
        g->scroll_x = 0;
    }
    if (g->scroll_x / 2 + WINDOW_TILES >= g->map.width) {
        g->scroll_x = (int16_t)((g->map.width - WINDOW_TILES) * 2);
    }
}

static void draw_object(struct game *g, const struct object *object)
{
    enum { SPRITE_BOSS_L20 = 26 };
    const struct sprite_frame *frame = game_object_frame(g, object);

    if (object->kind == KIND_GROWING_FIXTURE) {
        /* Grows from the floor: its top moves, but it does not travel. */
        game_draw_sprite(g, ID_NONE, frame, object->x, object->y, 0, 0);
    } else if (object->sprite == SPRITE_BOSS_L20) {
        /* Only its arm moves, to the left. Its place is its right edge. */
        game_draw_sprite(g, object->id, frame, object->x + frame->cols, object->y, -frame->cols, 0);
    } else {
        game_draw_sprite(g, object->id, frame, object->x, object->y, 0, 0);
    }
}

static void draw_doors(struct game *g)
{
    for (int i = PLAYER + 1; i <= g->object_count; i++) {
        if (g->objects[i].kind == KIND_DOOR) {
            draw_object(g, &g->objects[i]);
        }
    }
}

/* Layers move at (1 - 1/frames) of the level's speed; the frames fill in the steps between columns. */
/* The pictures of a layer differ only in how far they are moved left, so the layer's true position is not the one it is
 * drawn at. That one slides. */
static void record_parallax(struct game *g, int index, const struct sprite_frame *frame, int frames)
{
    const struct parallax_layer *layer = &g->parallax[index];
    struct scene_sprite sprite;

    sprite.id = (uint32_t)(ID_PARALLAX + index);
    sprite.frame = frame;
    sprite.x = layer->base_x * COLUMN_W + g->scroll_x * COLUMN_W * (frames - 1) / frames;
    sprite.y = layer->y;
    sprite.offset_x = (int16_t)(layer->x * COLUMN_W - sprite.x);
    sprite.offset_y = 0;
    scene_add(&g->scenes, &sprite);
}

static void draw_parallax(struct game *g)
{
    for (int i = 0; i < g->parallax_count; i++) {
        struct parallax_layer *layer = &g->parallax[i];
        int frames = g->assets->sprites[layer->sprite].frame_count;
        int offset = (2 * g->scroll_x * (frames - 1) + frames) / (2 * frames); /* rounded half up */

        layer->x = (int16_t)(layer->base_x + offset);
        const struct sprite_frame *frame = game_sprite_frame(g, layer->sprite, g->scroll_x % frames + 1);
        render_sprite(&g->renderer, frame, layer->x, layer->y, g->scroll_x);
        record_parallax(g, i, frame, frames);
    }
}

/* Block 1 stands for the player while the other objects move. */
static void set_player_block(struct game *g)
{
    const struct object *player = &g->objects[PLAYER];
    const struct sprite_frame *frame = game_object_frame(g, player);
    struct block *block = &g->blocks[1];

    block->left = player->x;
    block->top = player->y;
    block->right = (int16_t)(player->x + frame->cols - 1);
    block->bottom = (int16_t)(player->y + frame->rows - 1);
    block->coll_class = CLASS_PLAYER;
}

static void update_dying(struct game *g, int index)
{
    enum { SLOW_DEATH = 255 };
    struct object *object = &g->objects[index];

    if (object->aux != SLOW_DEATH || g->frame_counter % 2 == 0) {
        object->frame++;
    }
    if (object->frame > g->assets->sprites[object->sprite].frame_count) {
        obj_delete(g, index);
    }
    sound_queue_effect(g, SOUND_DYING);
}

/* The dead player rises out of the picture. Returns true when that is over. */
static bool update_dead_player(struct game *g)
{
    struct object *player = &g->objects[PLAYER];

    player->y = (int16_t)(player->y - 4);
    if (player->y >= -10) {
        return false;
    }
    g->entry_mode = ENTER_AFTER_DEATH;
    return true;
}

/* Returns true if the room ends. */
static bool update_object(struct game *g, int index)
{
    switch ((enum object_kind)g->objects[index].kind) {
    case KIND_PLAYER:
        return player_update(g);
    case KIND_PLAYER_DEAD:
        return update_dead_player(g);
    case KIND_ITEM:
        if (g->objects[index].hp == 0) {
            obj_delete(g, index);
        }
        break;
    case KIND_DYING:
        update_dying(g, index);
        break;
    case KIND_HOMING_MISSILE:
        update_homing_missile(g, index);
        break;
    case KIND_SLOW_WALKER:
        update_slow_walker(g, index);
        break;
    case KIND_CHASE_HOPPER:
        update_chase_hopper(g, index);
        break;
    case KIND_PING_PONG_FIXTURE:
        update_ping_pong_fixture(g, index);
        break;
    case KIND_GROWING_FIXTURE:
        update_growing_fixture(g, index);
        break;
    case KIND_BOUNCING_BALL:
        update_bouncing_ball(g, index);
        break;
    case KIND_HOPPER:
        update_hopper(g, index);
        break;
    case KIND_BOMBER:
        update_bomber(g, index);
        break;
    case KIND_BOMB:
        update_bomb(g, index);
        break;
    case KIND_FAST_WALKER:
        update_fast_walker(g, index);
        break;
    case KIND_PATROLLER:
        update_patroller(g, index);
        break;
    case KIND_CEILING_DROPPER:
        update_ceiling_dropper(g, index);
        break;
    case KIND_HOMING_FLYER:
        update_homing_flyer(g, index);
        break;
    case KIND_BOUNCING_BLOB:
        update_bouncing_blob(g, index);
        break;
    case KIND_BOSS_L8:
        update_boss_l8(g, index);
        break;
    case KIND_BOSS_L8_SEGMENT:
        update_boss_l8_segment(g, index);
        break;
    case KIND_BOSS_L12:
        update_boss_l12(g, index);
        break;
    case KIND_BOSS_L12_RIDER:
        update_boss_l12_rider(g, index);
        break;
    case KIND_FUSE:
        update_fuse(g, index);
        break;
    case KIND_BOSS_L20:
        update_boss_l20(g, index);
        break;
    case KIND_BOSS_L16:
        update_boss_l16(g, index);
        break;
    case KIND_BOUNCING_FLYER:
        update_bouncing_flyer(g, index);
        break;
    case KIND_DOOR:
    case KIND_BOUNCE_BLOCK:
    case KIND_COUNT:
        break;
    }
    return false;
}

static bool is_far_outside(const struct game *g, const struct object *object)
{
    return g->scroll_x - object->x > 5 || object->x - g->scroll_x - 23 > 5;
}

/* Handles one queued key. Returns true if the room ends. */
static bool take_key(struct game *g)
{
    if (!keys_pending(&g->keys)) {
        return false;
    }
    g->last_key = keys_take(&g->keys);

    bool ctrl = g->keys.down[SCAN_CTRL];
    if (g->last_key == SCAN_P && ctrl) {
        g->last_key = wait_key(g);
    } else if (g->last_key == SCAN_F1 && g->objects[PLAYER].kind == KIND_PLAYER) {
        g->help_request = true;
    } else if (g->last_key == SCAN_Q && ctrl) {
        if (g->level == 1) {
            game_quit(g);
        }
        g->level = 1;
        return true;
    } else if (g->last_key == SCAN_S && ctrl) {
        g->sound_on = !g->sound_on;
        if (!g->sound_on) {
            sound_stop_tune(g);
        } else if (g->level == 1) {
            sound_play_tune(g, TUNE_TITLE);
        }
    }
    return false;
}

/* Objects take their turns from the last to the player. Returns true if the room ends. */
static bool update_objects(struct game *g)
{
    for (int index = g->object_count; index >= PLAYER; index--) {
        /* Deleting an object moves the last one into its slot; what follows here then applies to that one. */
        struct object *object = &g->objects[index];

        g->block_count = index == PLAYER ? 0 : 1;
        if (object->y > LOWEST_Y && object->kind != KIND_BOUNCING_BLOB) {
            if (index != PLAYER) {
                obj_delete(g, index);
            } else if (object->kind == KIND_PLAYER) {
                object->hp = 0;
                g->entry_mode = ENTER_AFTER_DEATH;
                return true;
            }
        } else if (update_object(g, index)) {
            return true;
        }

        if (index == PLAYER) {
            player_draw(g);
        } else {
            if (!object->persistent && is_far_outside(g, object)) {
                obj_delete(g, index);
            }
            if (index <= g->object_count && object->kind != KIND_DOOR) {
                draw_object(g, object);
            }
        }
        if (take_key(g)) {
            return true;
        }
    }
    return false;
}

static void show_drawn_page(struct game *g)
{
    if (g->scroll_in_next) {
        g->scroll_in_next = false;
        scr_scroll_in(g);
        render_set_draw_page(&g->renderer, 0);
    } else {
        render_show_page(&g->renderer, g->renderer.draw_page);
    }
}

/* After the last boss: lets the death play, then shows the end. Returns true if the room ends. */
static bool run_end_countdown(struct game *g)
{
    if (g->end_countdown == 0) {
        return false;
    }
    g->end_countdown--;
    if (g->end_countdown < 3 && g->renderer.draw_page == 0) {
        scr_show_victory(g);
        return true;
    }
    return false;
}

static void show_new_score(struct game *g)
{
    enum { EXTRA_LIFE_EVERY = 10000 };

    if (!g->score_changed) {
        return;
    }
    hud_draw_score(g);
    g->score_changed = false;
    if (g->score > g->next_life_score && g->lives < MAX_LIVES) {
        hud_set_lives(g, (uint8_t)(g->lives + 1));
        sound_queue_effect(g, SOUND_EXTRA_LIFE);
        g->next_life_score += EXTRA_LIFE_EVERY;
    }
}

bool game_draw_update(struct game *g)
{
    if (leave_at_edge(g)) {
        return true;
    }
    render_set_draw_page(&g->renderer, (uint8_t)(1 - g->renderer.draw_page));
    run_item_timers(g); /* may change the draw page: the original's flicker */
    scroll_to_player(g);
    uint8_t page = g->renderer.draw_page;
    g->picture_shown = false;
    render_playfield(&g->renderer, g->tile_set, &g->map, g->scroll_x, g->frame_counter);
    scene_begin(&g->scenes, g->tile_set, &g->map, g->scroll_x, g->frame_counter);
    g->frame_counter++;
    draw_doors(g);
    obj_update_projectiles(g);
    draw_parallax(g);
    set_player_block(g);
    if (update_objects(g)) {
        return true;
    }
    p1_update_follower(g);
    scene_end(&g->scenes);
    if (g->renderer.draw_page != page || g->picture_shown) {
        /* Using the scroll changes the draw page in the middle of an update, and reading the high scores fills it. The
         * rest of the sprites then land on another picture, as in the original, and no slide can end on that. */
        scene_reset(&g->scenes);
    }
    return false;
}

/* Returns true if the room ends. */
static bool play_update(struct game *g)
{
    if (wait_update(g, PLACE_ROOM) || game_draw_update(g)) {
        return true;
    }
    show_drawn_page(g);
    if (run_end_countdown(g)) {
        return true;
    }
    if (g->help_request && g->renderer.draw_page == 0) {
        scr_show_help(g);
        g->help_request = false;
    }
    show_new_score(g);
    sound_play_queued(g);
    if (g->objects[PLAYER].kind == KIND_PLAYER) {
        obj_try_spawn_random_enemy(g);
    }
    return false;
}

/* game_PlayRoom, EMONKEY 1000:369a */
void game_play_room(struct game *g)
{
    start_room(g);
    while (!play_update(g)) {
    }
}
