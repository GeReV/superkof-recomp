#include "game/bosses.h"

#include "game/collision.h"
#include "game/level_data.h"
#include "game/object.h"
#include "game/random.h"
#include "game/setup.h"

/* aux 255 makes a death play at half speed. */
enum { SLOW_DEATH = 255, MAIN_BOSS = 2 };

/* The segments blow up one after the other. */
static void light_fuses(struct game *g)
{
    for (int i = MAIN_BOSS + 1; i <= g->object_count; i++) {
        g->objects[i].kind = KIND_FUSE;
        g->objects[i].aux = (uint8_t)(i - MAIN_BOSS);
    }
}

void update_boss_l8(struct game *g, int index)
{
    struct object *object = &g->objects[index];

    if (object->hp == 0) {
        obj_start_dying(object, 3);
        light_fuses(g);
        map_patch_level_8_after_boss(g);
        g->present[PRESENT_BOSS_L8] = false;
        return;
    }
    if (object->dy < 14) {
        object->dy = (int8_t)(object->dy + 2);
    }
    coll_add_map_blocks_around(g, index);
    object->saved_dx = object->dx;
    if (object->saved_dx == 0) {
        object->saved_dx = (int8_t)(random_below(&g->random_seed, 2) * 2 - 1);
    }
    obj_move_x_collide(g, object);
    obj_move_y_collide(g, object);
    if (object->dx == 0) {
        object->dx = (int8_t)-object->saved_dx;
    }
    object->frame = object->dx > 0 ? 1 : 2;
    obj_probe_ground(g, object);
    if (obj_is_on_ground(object)) {
        object->dy = -12;
    }
}

/* Each segment goes where the one before it was. Objects move from last to first, so that is one update late. */
void update_boss_l8_segment(struct game *g, int index)
{
    g->objects[index].x = g->objects[index - 1].x;
    g->objects[index].y = g->objects[index - 1].y;
}

void update_fuse(struct game *g, int index)
{
    struct object *object = &g->objects[index];

    if (object->aux == 0) {
        obj_start_dying(object, 2);
    } else {
        object->aux--;
    }
}

/* Moves up and down between two heights. */
static void hover(struct object *object, int top, int bottom)
{
    if (object->y >= bottom) {
        object->dy = -2;
    }
    if (object->y <= top) {
        object->dy = 2;
    }
    object->y = (int16_t)(object->y + object->dy);
}

void update_boss_l12(struct game *g, int index)
{
    enum { SPRITE_BOMBER = 10, SPRITE_ANGRY = 37, ANGRY_BELOW_HP = 7 };
    struct object *object = &g->objects[index];

    if (object->hp == 0) {
        g->present[PRESENT_BOSS_L12] = false;
        object->aux = SLOW_DEATH;
        obj_start_dying(object, 3);
        return;
    }
    if (object->frame == 1) {
        object->frame = 2;
        if (random_below(&g->random_seed, 4) == 0) {
            obj_spawn_in_play(g, object->x - 1, object->y + 5, 1, SPRITE_BOMBER, KIND_BOMBER, 2);
        }
    } else if (object->frame == 3) {
        object->frame = 2;
        object->aux = 1;
    } else if (object->frame == 2) {
        if (object->aux == 1) {
            object->aux = 0;
            object->frame = 1;
        } else {
            object->frame = 3;
        }
    }
    hover(object, 70, 85);
    if (object->hp < ANGRY_BELOW_HP) {
        object->sprite = SPRITE_ANGRY;
    }
}

void update_boss_l12_rider(struct game *g, int index)
{
    const struct object *boss = &g->objects[MAIN_BOSS];

    if (boss->kind == KIND_DYING) {
        obj_delete(g, index);
        return;
    }
    g->objects[index].y = (int16_t)(boss->y + 17 + boss->dy);
}

static void throw_ball(struct game *g, const struct object *boss)
{
    enum { SPRITE_BALL = 8 };
    struct object *ball = obj_spawn_in_play(g, boss->x, boss->y, 1, SPRITE_BALL, KIND_BOUNCING_BALL, 0);

    if (ball != NULL) {
        ball->dy = (int8_t)(random_below(&g->random_seed, 20) - 10);
        ball->saved_dy = ball->dy;
        ball->dx = -1;
    }
}

void update_boss_l16(struct game *g, int index)
{
    struct object *object = &g->objects[index];

    if (object->hp == 0) {
        g->present[PRESENT_BOSS_L16] = false;
        object->aux = SLOW_DEATH;
        obj_start_dying(object, 4);
        return;
    }
    switch (object->frame) {
    case 1:
        object->frame = 2;
        throw_ball(g, object);
        break;
    case 2:
        object->frame = 3;
        break;
    case 3:
        if (random_below(&g->random_seed, 7) == 0) {
            object->frame = 1;
        }
        break;
    default:
        break;
    }
}

static void choose_boss_l20_frame(struct game *g, struct object *object)
{
    if (object->frame == 2) {
        if (object->aux == 1) {
            object->frame = 3;
            object->aux = 0;
        } else {
            object->frame = random_below(&g->random_seed, 2) == 0 ? 1 : 4;
        }
    } else if (object->frame == 3) {
        object->frame = 2;
        object->aux = 0;
    } else {
        object->frame = 2;
        object->aux = 1;
    }
}

void update_boss_l20(struct game *g, int index)
{
    enum { SPRITE_MISSILE = 30, UPDATES_TO_VICTORY = 20, FRAME_FIRE = 4 };
    struct object *object = &g->objects[index];

    if (object->hp == 0) {
        obj_start_dying(object, 5);
        object->x = 65;
        object->aux = SLOW_DEATH;
        g->present[PRESENT_BOSS_L20] = false;
        g->end_countdown = UPDATES_TO_VICTORY;
        return;
    }
    choose_boss_l20_frame(g, object);
    if (object->frame == FRAME_FIRE) {
        struct object *missile =
            obj_spawn_in_play(g, object->x - 1, object->y + 28, 1, SPRITE_MISSILE, KIND_HOMING_MISSILE, 3);
        if (missile != NULL) {
            missile->dy = 8;
        }
        object->x = 63;
        object->aux = 1;
    } else {
        object->x = object->frame == 1 ? 65 : 64;
    }
    hover(object, 66, 80);
}

void update_homing_missile(struct game *g, int index)
{
    enum { END_OF_FLIGHT_X = 42 };
    struct object *object = &g->objects[index];
    int player_y = g->objects[PLAYER].y;

    if (object->x < END_OF_FLIGHT_X || object->hp == 0) {
        obj_delete(g, index);
        return;
    }
    object->x--;
    if (object->frame < 3) {
        object->y = (int16_t)(object->y + 3);
    } else if (object->frame == 4) {
        object->y++;
    } else {
        object->y = (int16_t)(object->y + direction_to(object->y, player_y));
    }
    if (object->frame < 5) {
        object->frame++;
    }
}
