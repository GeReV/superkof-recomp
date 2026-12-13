#include "game/player.h"

#include "game/collision.h"
#include "game/doors.h"
#include "game/hud.h"
#include "game/object.h"
#include "game/quick.h"
#include "game/screens.h"
#include "game/sound.h"

enum {
    SPRITE_PLAYER = 1,
    SPRITE_PLAYER_FLASHING = 41,
    SPRITE_COMPANION = 32,
    SPRITE_COMPANION_FLASHING = 39
};

enum {
    FRAME_WALK_RIGHT = 1, /* and 2 */
    FRAME_JUMP_RIGHT = 4, /* 3 on the way up */
    FRAME_WALK_LEFT = 5,  /* and 6 */
    FRAME_JUMP_LEFT = 8,  /* 7 on the way up */
    FRAME_SHOOT_RIGHT = 9,
    FRAME_SHOOT_LEFT = 10,
    FRAME_SHOOT_UP_RIGHT = 11,
    FRAME_SHOOT_UP_LEFT = 12,
    FRAME_DEAD = 13
};

/* The companion sits beside the player, so only the player's own position slides. */
static void draw_companion(struct game *g, int offset_x, int offset_y)
{
    const struct object *player = &g->objects[PLAYER];
    uint8_t frame = player->frame;
    int first_frame;

    if (frame == FRAME_DEAD) {
        return;
    }
    if (frame <= FRAME_JUMP_RIGHT || frame == FRAME_SHOOT_RIGHT || frame == FRAME_SHOOT_UP_RIGHT) {
        offset_x -= 1;
        first_frame = 1;
    } else {
        offset_x += 2;
        first_frame = 3;
    }

    switch (frame) {
    case FRAME_SHOOT_RIGHT:
        offset_y--;
        break;
    case FRAME_SHOOT_LEFT:
        offset_x += 2;
        offset_y--;
        break;
    case FRAME_JUMP_RIGHT:
    case FRAME_JUMP_LEFT:
        offset_y -= 3;
        break;
    case FRAME_SHOOT_UP_RIGHT:
    case FRAME_SHOOT_UP_LEFT:
        offset_y += 10;
        break;
    default:
        break;
    }

    int sprite = player->sprite == SPRITE_PLAYER ? SPRITE_COMPANION : SPRITE_COMPANION_FLASHING;
    game_draw_sprite(g, ID_COMPANION, game_sprite_frame(g, sprite, first_frame + g->renderer.draw_page), player->x,
                     player->y, offset_x, offset_y);
}

/* p1_DrawCompanion, EMONKEY 1000:1b52. Its two pictures take turns with the pages. */
void p1_draw_companion(struct game *g)
{
    draw_companion(g, 0, 0);
}

void player_draw(struct game *g)
{
    const struct object *player = &g->objects[PLAYER];
    int offset_x = 0;
    int offset_y = 0;

    if (player->frame == FRAME_SHOOT_LEFT) {
        offset_x = -2;
    } else if (player->frame == FRAME_SHOOT_UP_RIGHT || player->frame == FRAME_SHOOT_UP_LEFT) {
        offset_y = -10;
    }
    game_draw_sprite(g, ID_PLAYER, game_object_frame(g, player), player->x, player->y, offset_x, offset_y);
    draw_companion(g, offset_x, offset_y);
}

static void end_shooting_frame(struct object *player)
{
    if (player->frame == FRAME_SHOOT_RIGHT || player->frame == FRAME_SHOOT_UP_RIGHT) {
        player->frame = FRAME_WALK_RIGHT;
    } else if (player->frame >= FRAME_SHOOT_LEFT) {
        player->frame = FRAME_WALK_LEFT;
    }
}

static void move_player(struct game *g, struct object *player)
{
    if (player->dy < 14) {
        bool held_up = g->keys.down[SCAN_UP] && player->dy < 0; /* makes the jump higher */
        player->dy = (int8_t)(player->dy + (held_up ? 1 : 2));
    }
    player->dx = (int8_t)(g->keys.down[SCAN_RIGHT] - g->keys.down[SCAN_LEFT]);
    if (player->dx != 0) {
        obj_move_x_collide(g, player);
    }
    if (player->dy != 0) {
        obj_move_y_collide(g, player);
    }
    obj_probe_ground(g, player);
}

int8_t player_jump_speed(const struct game *g)
{
    return g->super_jump_timer > 0 ? -11 : -9;
}

static void walk(struct game *g, struct object *player)
{
    if (player->frame == FRAME_JUMP_RIGHT || player->frame == FRAME_JUMP_LEFT) {
        sound_queue_effect(g, SOUND_LAND);
    }
    if (player->dx > 0) {
        player->frame = player->frame != FRAME_WALK_RIGHT ? FRAME_WALK_RIGHT : FRAME_WALK_RIGHT + 1;
    } else if (player->dx < 0) {
        player->frame = player->frame != FRAME_WALK_LEFT ? FRAME_WALK_LEFT : FRAME_WALK_LEFT + 1;
    } else {
        player->frame = player->frame <= FRAME_JUMP_RIGHT ? FRAME_WALK_RIGHT : FRAME_WALK_LEFT;
    }
    if (g->keys.down[SCAN_UP]) {
        player->dy = player_jump_speed(g);
    }
}

static void choose_air_frame(struct object *player)
{
    bool right = player->dx > 0 || (player->dx == 0 && player->frame <= FRAME_JUMP_RIGHT);
    player->frame = right ? FRAME_JUMP_RIGHT : FRAME_JUMP_LEFT;
    if (player->dy < 0) {
        player->frame--;
    }
}

void player_choose_frame(struct game *g, struct object *player, bool change_legs)
{
    if (player->frame >= FRAME_SHOOT_RIGHT) {
        return;
    }
    if (!obj_is_on_ground(player)) {
        choose_air_frame(player);
        return;
    }
    if (player->frame == FRAME_JUMP_RIGHT || player->frame == FRAME_JUMP_LEFT) {
        sound_queue_effect(g, SOUND_LAND);
    }
    uint8_t first = player->dx > 0 || (player->dx == 0 && player->frame <= FRAME_JUMP_RIGHT) ? FRAME_WALK_RIGHT
                                                                                            : FRAME_WALK_LEFT;
    bool walking = player->frame == first || player->frame == first + 1;
    if (player->dx == 0 || !walking) {
        player->frame = first;
    } else if (change_legs) {
        player->frame = (uint8_t)(player->frame == first ? first + 1 : first);
    }
}

/* Lands on an enemy, or on an item. */
void player_stomp(struct game *g, struct object *player)
{
    int index = player->ground_block + 1;

    player->dy = player_jump_speed(g);
    if (g->objects[index].kind != KIND_ITEM && g->objects[index].hp > 0) {
        obj_hit_and_score(g, index, 2);
    }
    sound_queue_effect(g, SOUND_STOMP);
}

static bool is_hurt_by_scroll(int8_t kind)
{
    return kind != KIND_DYING && kind != KIND_PLAYER_DEAD && kind != KIND_ITEM && kind != KIND_DOOR;
}

static void use_scroll(struct game *g)
{
    for (int i = PLAYER + 1; i <= g->object_count; i++) {
        if (is_hurt_by_scroll(g->objects[i].kind)) {
            obj_hit_and_score(g, i, 4);
        }
    }
    hud_erase_item_on_page(g, 2, 0, 0);
    hud_erase_item_on_page(g, 2, 0, 1);
}

static bool can_open(const struct game *g, uint8_t door_id)
{
    if (door_id == DOOR_NEEDS_MONKEY) {
        return g->item_flags[SLOT_MONKEY];
    }
    if (door_id == DOOR_NEEDS_KEY) {
        return g->item_flags[SLOT_KEY];
    }
    return true;
}

/* Returns true if the player went through a door. */
static bool try_door(struct game *g, struct object *player)
{
    int index = coll_find_door_at_player(g);

    player->aux = (uint8_t)index;
    if (index == 0) {
        return false;
    }
    if (g->objects[index].aux == DOOR_HIGH_SCORES) {
        sound_play_tune(g, TUNE_HIGH_SCORE);
        hs_show_table(g, 1);
        sound_play_tune(g, TUNE_TITLE);
        return false;
    }
    if (!can_open(g, g->objects[index].aux)) {
        sound_queue_effect(g, SOUND_LOCKED);
        return false;
    }
    lvl_enter_door(g, index);
    return true;
}

static void shoot(struct game *g, struct object *player)
{
    enum { IMAGE_RIGHT = 0, IMAGE_LEFT = 2, IMAGE_UP = 4 };
    struct shot *shot = &g->shots[g->shot_count++];
    bool right = player->frame <= FRAME_JUMP_RIGHT;

    if (g->keys.down[SCAN_PAD5]) {
        player->frame = right ? FRAME_SHOOT_UP_RIGHT : FRAME_SHOOT_UP_LEFT;
        shot->x = (int16_t)(player->x + (right ? 1 : 0));
        shot->y = (int16_t)(player->y - 15);
        shot->dx = 0;
        shot->dy = -16;
        shot->image = IMAGE_UP;
    } else {
        player->frame = right ? FRAME_SHOOT_RIGHT : FRAME_SHOOT_LEFT;
        shot->x = (int16_t)(player->x + (right ? 3 : -3));
        shot->y = (int16_t)(player->y + 5);
        shot->dx = right ? 2 : -2;
        shot->dy = 0;
        shot->image = right ? IMAGE_RIGHT : IMAGE_LEFT;
    }
    shot->id = game_new_id(g);
    sound_queue_effect(g, SOUND_SHOT);
    g->keys.down[SCAN_SPACE] = false; /* one shot for each press */
    g->keys.down[SCAN_PAD5] = false;
}

static void drink_potion(struct game *g)
{
    if (g->objects[PLAYER].hp == FULL_ENERGY && g->lives < MAX_LIVES) {
        hud_set_lives(g, (uint8_t)(g->lives + 1));
        sound_queue_effect(g, SOUND_EXTRA_LIFE);
    } else {
        hud_refill_energy_bar(g);
    }
}

static void take_item(struct game *g, struct object *item)
{
    enum { INVINCIBLE_UPDATES = 200, SUPER_JUMP_UPDATES = 255 };

    item->hp = 0;
    switch (item->frame) {
    case ITEM_RING:
        hud_add_item(g, ITEM_RING, 0, 1);
        g->invincible_timer = INVINCIBLE_UPDATES;
        break;
    case ITEM_FIREBALL:
        hud_add_item(g, ITEM_FIREBALL, 0, 0);
        break;
    case ITEM_BOOTS:
        hud_add_item(g, ITEM_BOOTS, 1, 0);
        g->super_jump_timer = SUPER_JUMP_UPDATES;
        break;
    case ITEM_POTION:
        drink_potion(g);
        break;
    case ITEM_SCROLL:
        hud_add_item(g, ITEM_SCROLL, 2, 0);
        break;
    case ITEM_KEY:
        hud_add_item(g, ITEM_KEY, 1, 1);
        break;
    case ITEM_MONKEY:
        hud_add_item(g, ITEM_MONKEY, 2, 1);
        g->follower_on = true;
        p1_reset_follower_trail(g);
        break;
    case ITEM_MONEY_BAG:
        g->score += 250;
        break;
    case ITEM_DIAMOND:
        g->score += 500;
        break;
    case ITEM_RUBY:
        g->score += 1000;
        break;
    case ITEM_CHEST:
        g->score += 2000;
        break;
    default:
        break;
    }
    /* The ring and the boots come back each time the level is entered. */
    if (item->frame != ITEM_RING && item->frame != ITEM_BOOTS) {
        g->present[item->aux] = false;
    }
    if (item->frame >= ITEM_MONEY_BAG) {
        g->score_changed = true;
    }
}

static void touch_things(struct game *g, struct object *player)
{
    if (coll_player_touches_deadly(g)) {
        p1_drain_energy(g, player->hp);
        return;
    }

    int index = coll_find_touched_enemy_or_item(g);
    player->aux = (uint8_t)index;
    if (index == 0) {
        return;
    }
    struct object *touched = &g->objects[index];
    if (touched->kind == KIND_ITEM) {
        take_item(g, touched);
        return;
    }
    if (g->invincible_timer == 0 && touched->hp > 0) {
        p1_drain_energy(g, (uint8_t)(touched->hp / 2 + 1));
    }
    touched->hp = 0;
}

/* The player's part of game_PlayRoom, EMONKEY 1000:369a */
bool player_update(struct game *g)
{
    struct object *player = &g->objects[PLAYER];

    if (player->hp == 0) {
        player->frame = FRAME_DEAD;
        player->sprite = SPRITE_PLAYER;
        player->kind = KIND_PLAYER_DEAD;
        return false;
    }
    end_shooting_frame(player);
    if (g->invincible_timer > 0) {
        player->sprite = (uint8_t)(SPRITE_PLAYER + SPRITE_PLAYER_FLASHING - player->sprite);
    }

    coll_build_object_blocks(g);
    coll_add_map_blocks_around(g, PLAYER);
    if (quick_is_running(g)) {
        player_choose_frame(g, player, false); /* it has moved already; this ends a shooting frame in the air */
    } else {
        move_player(g, player);
        if (obj_is_on_ground(player)) {
            walk(g, player);
        } else {
            choose_air_frame(player);
        }
        if (player->ground_class == CLASS_ENEMY) {
            player_stomp(g, player);
        }
    }
    if (g->keys.down[SCAN_M] && g->item_flags[SLOT_SCROLL]) {
        use_scroll(g);
    }
    if (g->keys.down[SCAN_DOWN] && obj_is_on_ground(player) && try_door(g, player)) {
        return true;
    }
    if ((g->keys.down[SCAN_SPACE] || g->keys.down[SCAN_PAD5]) && g->item_flags[SLOT_FIREBALL] &&
        g->shot_count < MAX_SHOTS) {
        shoot(g, player);
    }
    touch_things(g, player);
    g->quick.stomped_id = 0;
    return false;
}

/* p1_ResetFollowerTrail, EMONKEY 1000:366c */
void p1_reset_follower_trail(struct game *g)
{
    g->trail_slot = 1;
    g->trail[0].x = g->objects[PLAYER].x;
    g->trail[0].y = g->objects[PLAYER].y;
    g->trail[0].frame = 1;
    g->trail[1] = g->trail[0];
    quick_restart_path(g);
}

/* The follower's sprite has 3 frames for each side; the player's frames 1 to 4 and 5 to 8 are cut down to them. */
uint8_t player_follower_frame(uint8_t player_frame)
{
    switch (player_frame) {
    case 4:
    case 5:
    case 6:
        return (uint8_t)(player_frame - 1);
    case 9:
    case 11:
        return 1;
    case 10:
    case 12:
        return 4;
    default:
        return player_frame >= 7 ? 6 : player_frame;
    }
}

void p1_update_follower(struct game *g)
{
    const struct object *player = &g->objects[PLAYER];
    struct object *follower = &g->objects[FOLLOWER];
    const struct trail_step *last = &g->trail[g->trail_slot - 1];

    if (!g->follower_on || player->kind != KIND_PLAYER) {
        return;
    }
    if (player->x != last->x || player->y != last->y || follower->frame == 3 || follower->frame == 6) {
        g->trail_slot = (uint8_t)(3 - g->trail_slot);

        struct trail_step *step = &g->trail[g->trail_slot - 1];
        follower->x = step->x;
        follower->y = (int16_t)(step->y + 3);
        follower->frame = player_follower_frame(step->frame);
        step->x = player->x;
        step->y = player->y;
        step->frame = player->frame;
    }
    game_draw_sprite(g, ID_FOLLOWER, game_object_frame(g, follower), follower->x, follower->y, 0, 0);
}
