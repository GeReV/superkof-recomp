#include "game/object.h"

#include <assert.h>

#include "game/level_data.h"

static uint8_t class_of_kind(enum object_kind kind)
{
    switch (kind) {
    case KIND_BOSS_L8_SEGMENT:
    case KIND_BOSS_L8:
    case KIND_BOSS_L20:
    case KIND_BOSS_L12_RIDER:
    case KIND_BOSS_L12:
    case KIND_BOSS_L16:
    case KIND_GROWING_FIXTURE:
    case KIND_PING_PONG_FIXTURE:
        return CLASS_DEADLY;
    case KIND_DOOR:
        return CLASS_DOOR;
    case KIND_ITEM:
        return CLASS_ITEM;
    default:
        return CLASS_ENEMY;
    }
}

/* obj_Spawn, EMONKEY 1000:0edb. What it does not set stays from the slot's last object. */
void obj_spawn(struct game *g, int x, int y, uint8_t frame, uint8_t sprite, enum object_kind kind, uint8_t hp)
{
    assert(g->object_count + 1 < OBJECT_SLOTS);
    g->object_count++;

    struct object *object = &g->objects[g->object_count];
    object->x = (int16_t)x;
    object->y = (int16_t)y;
    object->frame = frame;
    object->sprite = sprite;
    object->hp = hp;
    object->kind = (int8_t)kind;
    object->persistent = false;
    object->coll_class = class_of_kind(kind);
    object->dx = 0;
    object->dy = 0;
    object->aux = 0;
    object->id = game_new_id(g);
}

struct object *obj_spawn_in_play(struct game *g, int x, int y, uint8_t frame, uint8_t sprite, enum object_kind kind,
                                 uint8_t hp)
{
    if (g->object_count >= SPAWN_LIMIT) {
        return NULL;
    }
    obj_spawn(g, x, y, frame, sprite, kind, hp);
    return &g->objects[g->object_count];
}

void obj_start_dying(struct object *object, uint8_t first_frame)
{
    object->frame = first_frame;
    object->kind = KIND_DYING;
}

int direction_to(int value, int target)
{
    return (target > value) - (target < value);
}

void obj_delete(struct game *g, int index)
{
    if (g->object_count <= PLAYER) {
        return;
    }
    g->objects[index] = g->objects[g->object_count];
    g->object_count--;
}

/* obj_MoveXCollide, EMONKEY 1000:0118 */
void obj_move_x_collide(struct game *g, struct object *object)
{
    const struct sprite_frame *frame = game_object_frame(g, object);
    int right_edge = object->x + frame->cols - 1;
    int bottom_edge = object->y + frame->rows - 1;

    for (int i = 1; i <= g->block_count; i++) {
        const struct block *block = &g->blocks[i];
        if (block->coll_class != CLASS_SOLID || block->top > bottom_edge || block->bottom < object->y) {
            continue;
        }
        /* Each block sees the distance the blocks before it left. */
        if (object->dx > 0) {
            if (block->left <= right_edge + object->dx && block->left > right_edge) {
                object->dx = (int8_t)(block->left - right_edge - 1);
            }
        } else if (block->right >= object->x + object->dx && block->right < object->x) {
            /* Positive: the original pushes the object away from a block on its left. */
            object->dx = (int8_t)(object->x - block->right - 1);
        }
    }
    object->x = (int16_t)(object->x + object->dx);
}

static bool stops_falling(uint8_t coll_class)
{
    return coll_class == CLASS_ENEMY || coll_class == CLASS_SOLID || coll_class == CLASS_PLATFORM;
}

static bool stops_rising(uint8_t coll_class)
{
    return coll_class == CLASS_SOLID || coll_class == CLASS_PLAYER;
}

/* obj_MoveYCollide, EMONKEY 1000:0354 */
void obj_move_y_collide(struct game *g, struct object *object)
{
    int right_edge = object->x + game_object_frame(g, object)->cols - 1;
    int bottom_edge = object->y + game_sprite_frame(g, object->sprite, 1)->rows - 1; /* always frame 1's height */
    bool falling = object->dy > 0;

    if (!falling && object->y + object->dy < -10) {
        object->dy = (int8_t)(-10 - object->y);
    }
    for (int i = 1; i <= g->block_count; i++) {
        const struct block *block = &g->blocks[i];
        if (block->left > right_edge || block->right < object->x) {
            continue;
        }
        if (falling) {
            if (stops_falling(block->coll_class) && block->top <= bottom_edge + object->dy &&
                block->top > bottom_edge) {
                object->dy = (int8_t)(block->top - bottom_edge - 1);
            }
        } else if (stops_rising(block->coll_class) && block->bottom >= object->y + object->dy &&
                   block->bottom < object->y) {
            object->dy = (int8_t)(block->bottom - object->y + 1);
        }
    }
    object->y = (int16_t)(object->y + object->dy);
}

bool obj_is_on_ground(const struct object *object)
{
    return object->ground_class == CLASS_SOLID || object->ground_class == CLASS_PLATFORM;
}

/* obj_ProbeGround, EMONKEY 1000:05dd */
void obj_probe_ground(struct game *g, struct object *object)
{
    const struct sprite_frame *frame = game_sprite_frame(g, object->sprite, 1);

    for (int i = 1; i <= g->block_count; i++) {
        const struct block *block = &g->blocks[i];
        if (block->left <= object->x + frame->cols - 1 && block->right >= object->x &&
            block->top == object->y + frame->rows) {
            object->ground_class = block->coll_class;
            object->ground_block = (uint8_t)i;
            return;
        }
    }
    object->ground_class = CLASS_NONE;
}

/* obj_HitAndScore, EMONKEY 1000:1e5b */
void obj_hit_and_score(struct game *g, int index, uint8_t damage)
{
    struct object *object = &g->objects[index];
    int hits;

    if (object->hp > damage) {
        object->hp = (uint8_t)(object->hp - damage);
        hits = damage;
    } else {
        hits = object->hp + 1;
        object->hp = 0;
    }
    assert(object->kind >= 0 && object->kind < KIND_COUNT);
    g->score += kind_points[object->kind] * hits;
    g->score_changed = true;
}
