#include "game/enemies.h"

#include "game/collision.h"
#include "game/object.h"
#include "game/random.h"
#include "game/sound.h"

enum { MAX_FALL_SPEED = 14, SPRITE_DROPPED_BOMB = 20 };

static const struct object *player_of(const struct game *g)
{
    return &g->objects[PLAYER];
}

static void fall_faster(struct object *object)
{
    if (object->dy < MAX_FALL_SPEED) {
        object->dy = (int8_t)(object->dy + 2);
    }
}

static void choose_chase_hopper_air_frame(struct object *object)
{
    bool right = object->dx > 0 || (object->dx == 0 && object->frame < 4);
    object->frame = right ? 3 : 6;
}

static void walk_chase_hopper(struct game *g, struct object *object)
{
    const struct object *player = player_of(g);

    if (object->frame == 3 || object->frame == 6) {
        sound_queue_effect(g, SOUND_LAND);
    }
    if (object->dx > 0) {
        object->frame = object->frame != 1 ? 1 : 2;
    } else if (object->dx < 0) {
        object->frame = object->frame != 4 ? 4 : 5;
    } else {
        object->frame = object->frame < 4 ? 1 : 4;
    }
    /* Jumps now and then while the player is higher up and not right above. */
    if (player->y + 15 < object->y && (player->x + 1 < object->x || object->x + 1 < player->x) &&
        random_below(&g->random_seed, 3) == 0) {
        object->dy = -11;
    }
}

void update_chase_hopper(struct game *g, int index)
{
    struct object *object = &g->objects[index];

    if (object->hp == 0) {
        obj_start_dying(object, 7);
        return;
    }
    coll_add_map_blocks_around(g, index);
    fall_faster(object);
    object->dx = (int8_t)direction_to(object->x, player_of(g)->x);
    if (object->dx != 0) {
        obj_move_x_collide(g, object);
    }
    if (object->dy != 0) {
        obj_move_y_collide(g, object);
    }
    obj_probe_ground(g, object);
    if (obj_is_on_ground(object)) {
        walk_chase_hopper(g, object);
    } else {
        choose_chase_hopper_air_frame(object);
    }
}

/* Both walkers stand still while the player is in their own column or the next one. */
static int8_t walker_direction(const struct game *g, const struct object *object)
{
    int player_x = player_of(g)->x;
    if (player_x + 1 < object->x) {
        return -1;
    }
    return player_x > object->x ? 1 : 0;
}

/* Moves at every other update, when it changes to the first frame of its side. */
static void walk_slowly(struct game *g, struct object *object, uint8_t first_frame)
{
    if (object->frame == first_frame) {
        object->frame++;
    } else {
        obj_move_x_collide(g, object);
        object->frame = first_frame;
    }
}

void update_slow_walker(struct game *g, int index)
{
    struct object *object = &g->objects[index];

    if (object->hp == 0) {
        obj_start_dying(object, 5);
        return;
    }
    object->dx = walker_direction(g, object);
    fall_faster(object);
    coll_add_map_blocks_around(g, index);
    obj_probe_ground(g, object);
    if (obj_is_on_ground(object) && object->dx != 0) {
        walk_slowly(g, object, object->dx > 0 ? 1 : 3);
    }
    if (object->dy != 0) {
        obj_move_y_collide(g, object);
    }
}

void update_fast_walker(struct game *g, int index)
{
    struct object *object = &g->objects[index];

    if (object->hp == 0) {
        obj_start_dying(object, 5);
        return;
    }
    object->dx = walker_direction(g, object);
    fall_faster(object);
    coll_add_map_blocks_around(g, index);
    obj_probe_ground(g, object);
    if (object->dx != 0) {
        uint8_t first_frame = object->dx > 0 ? 1 : 3;
        bool step = obj_is_on_ground(object) && object->frame == first_frame;
        object->frame = (uint8_t)(step ? first_frame + 1 : first_frame);
    }
    if (object->dy != 0) {
        obj_move_y_collide(g, object);
    }
    obj_move_x_collide(g, object);
}

/* -Round(speed * 0.9): rounds half away from zero. */
static int8_t bounce_speed(int8_t speed)
{
    int tenths = speed * 9;
    return (int8_t)-((tenths + (tenths < 0 ? -5 : 5)) / 10);
}

static void roll_ball(struct game *g, struct object *object)
{
    uint8_t frame_count = (uint8_t)g->assets->sprites[object->sprite].frame_count;

    if (object->dx < 0) {
        object->frame++;
        if (object->frame > frame_count) {
            object->frame = 1;
        }
    } else if (object->dx > 0) {
        object->frame--;
        if (object->frame == 0) {
            object->frame = frame_count;
        }
    }
}

void update_bouncing_ball(struct game *g, int index)
{
    struct object *object = &g->objects[index];

    object->hp = 1; /* nothing destroys it */
    roll_ball(g, object);
    object->saved_dy = object->dy;
    object->saved_dx = object->dx;
    fall_faster(object);
    coll_add_map_blocks_around(g, index);
    obj_move_x_collide(g, object);
    obj_move_y_collide(g, object);
    obj_probe_ground(g, object);
    if (obj_is_on_ground(object)) {
        object->dy = bounce_speed(object->saved_dy);
    }
    if (object->dx == 0 && object->dy != 0) {
        object->dx = (int8_t)-object->saved_dx;
    }
}

void update_hopper(struct game *g, int index)
{
    struct object *object = &g->objects[index];

    if (object->hp == 0) {
        obj_start_dying(object, 2);
        return;
    }
    object->dx = (int8_t)direction_to(object->x, player_of(g)->x);
    fall_faster(object);
    coll_add_map_blocks_around(g, index);
    if (object->aux == 0) {
        obj_move_x_collide(g, object);
    }
    obj_move_y_collide(g, object);
    obj_probe_ground(g, object);
    if (obj_is_on_ground(object)) {
        object->dy = -15;
        object->aux = 0;
    }
}

static void drop_bomb(struct game *g, struct object *object)
{
    enum { UPDATES_BEFORE_NEXT_BOMB = 10 };
    bool right = object->frame == 1;

    object->frame = right ? 3 : 4;
    obj_spawn_in_play(g, object->x + (right ? 1 : 0), object->y, 1, (uint8_t)(object->sprite + 1), KIND_BOMB, 1);
    /* With no room for the bomb, the original throws down whatever object is last. */
    g->objects[g->object_count].dy = 8;
    object->aux = UPDATES_BEFORE_NEXT_BOMB;
}

void update_bomber(struct game *g, int index)
{
    struct object *object = &g->objects[index];
    const struct object *player = player_of(g);

    if (object->aux > 0) {
        object->aux--;
        if (object->hp == 0) {
            obj_start_dying(object, 5);
        }
        return;
    }
    object->dy = (int8_t)(direction_to(object->y, player->y - 40) * 3);
    object->dx = (int8_t)direction_to(object->x, player->x);
    coll_add_map_blocks_around(g, index);
    object->frame = object->dx < 0 ? 2 : 1;
    obj_move_x_collide(g, object);
    obj_move_y_collide(g, object);
    if ((player->y > object->y && object->x == player->x) || object->hp == 0) {
        drop_bomb(g, object);
        if (object->hp == 0) {
            obj_start_dying(object, 5);
        }
    }
}

void update_bomb(struct game *g, int index)
{
    struct object *object = &g->objects[index];

    coll_add_map_blocks_around(g, index);
    obj_move_y_collide(g, object);
    if (object->dy == 0 || object->hp == 0) {
        obj_delete(g, index);
    }
}

void update_homing_flyer(struct game *g, int index)
{
    struct object *object = &g->objects[index];
    const struct object *player = player_of(g);

    if (object->hp == 0) {
        obj_start_dying(object, 3);
        return;
    }
    object->dy = (int8_t)(direction_to(object->y, player->y + 5) * 2);
    object->dx = (int8_t)direction_to(object->x, player->x);
    object->x = (int16_t)(object->x + object->dx);
    obj_move_y_collide(g, object);
    object->frame = object->dx > 0 ? 2 : 1;
}

/* Flaps: frames 1 2 3 2 to the right, 4 5 6 5 to the left. */
static void flap(struct object *object)
{
    uint8_t first = object->dx > 0 ? 1 : 4;
    bool in_cycle = object->frame < first + 2 && (first == 1 || object->frame >= first);

    if (object->dx == 0) {
        return;
    }
    if (object->aux == 1) {
        object->frame = first;
        object->aux = 0;
    } else if (in_cycle) {
        object->frame++;
    } else {
        object->frame = (uint8_t)(first + 1);
        object->aux = 1;
    }
}

void update_bouncing_flyer(struct game *g, int index)
{
    struct object *object = &g->objects[index];
    const struct object *player = player_of(g);

    if (object->hp == 0) {
        obj_start_dying(object, 7);
        return;
    }
    coll_add_map_blocks_around(g, index);
    object->saved_dx = object->dx;
    object->saved_dy = object->dy;
    obj_move_x_collide(g, object);
    obj_move_y_collide(g, object);

    /* Stopped: turn round, or start towards the player. */
    if (object->saved_dx == 0) {
        object->saved_dx = (int8_t)-direction_to(object->x, player->x);
    }
    if (object->saved_dy == 0) {
        object->saved_dy = (int8_t)(-direction_to(object->y, player->y) * 4);
    }
    if (object->dx == 0) {
        object->dx = (int8_t)-object->saved_dx;
    }
    if (object->dy == 0) {
        object->dy = (int8_t)-object->saved_dy;
    }
    object->dy = (int8_t)(direction_to(0, object->dy) * 4);

    /* Keep inside the window. */
    if ((object->x == g->scroll_x && object->dx < 0) || (object->x == g->scroll_x + 23 && object->dx > 0)) {
        object->dx = (int8_t)-object->dx;
    }
    if ((object->y <= 5 && object->dy < 0) || (object->y >= 145 && object->dy > 0)) {
        object->dy = (int8_t)-object->dy;
    }
    flap(object);
}

void update_ceiling_dropper(struct game *g, int index)
{
    enum { UPDATES_BEFORE_NEXT_DROP = 3 };
    struct object *object = &g->objects[index];
    int player_x = player_of(g)->x;

    if (object->aux > 0) {
        object->aux--;
        if (object->hp == 0) {
            obj_start_dying(object, 3);
        }
        if (object->aux == 0) {
            object->frame = 1;
        }
        return;
    }
    if (object->x != player_x && object->x + 1 != player_x && object->hp != 0) {
        return;
    }
    object->frame = 2;
    struct object *drop = obj_spawn_in_play(g, object->x + 1, object->y + 10, 1, SPRITE_DROPPED_BOMB, KIND_BOMB, 2);
    if (drop != NULL) {
        drop->dy = 8;
    }
    object->aux = UPDATES_BEFORE_NEXT_DROP;
    if (object->hp == 0) {
        obj_start_dying(object, 3);
    }
}
