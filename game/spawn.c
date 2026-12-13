#include "game/spawn.h"

#include "game/collision.h"
#include "game/level_data.h"
#include "game/object.h"
#include "game/random.h"

/* With the sprite and energy given by the caller: spawn_SlowWalkerSprite2, spawn_FastWalker, spawn_SlowWalkerSprite7,
 * spawn_SlowWalkerSprite21, spawn_ChaseHopper and spawn_HomingFlyer, EMONKEY 1000:22e1 to 23f9 and 1000:2575.
 *
 * Sets only what the original sets: the rest, such as aux, stays from the slot's last object. */
static void become(struct object *object, enum object_kind kind, uint8_t sprite, uint8_t hp)
{
    object->kind = (int8_t)kind;
    object->sprite = sprite;
    object->hp = hp;
    object->coll_class = CLASS_ENEMY;
}

/* spawn_FlyerSprite3, spawn_FlyerSprite2B and spawn_FlyerSpriteC, EMONKEY 1000:21f3 to 2297 */
static void become_flyer(struct object *object, uint8_t sprite, uint8_t hp)
{
    become(object, KIND_BOUNCING_FLYER, sprite, hp);
    object->dy = 4;
}

static uint8_t either_sprite(struct game *g, uint8_t first, uint8_t second)
{
    return random_below(&g->random_seed, 2) == 0 ? first : second;
}

/* spawn_BouncingBall, EMONKEY 1000:243b */
static void become_ball(const struct game *g, struct object *object, uint8_t sprite)
{
    become(object, KIND_BOUNCING_BALL, sprite, 0);
    object->dy = 14;
    object->dx = (int8_t)direction_to(object->x, g->objects[PLAYER].x);
    object->y = 0;
}

/* spawn_Hopper, EMONKEY 1000:24c5 */
static void become_hopper(struct game *g, struct object *object)
{
    object->aux = 0;
    become(object, KIND_HOPPER, either_sprite(g, 9, 34), 3);
}

/* spawn_Bomber, EMONKEY 1000:251f */
static void become_bomber(struct object *object, uint8_t sprite)
{
    become(object, KIND_BOMBER, sprite, 2);
    object->aux = 0;
}

static void choose_for_levels_2_to_4(struct game *g, struct object *object)
{
    uint16_t roll = random_below(&g->random_seed, 10);
    if (roll <= 4) {
        become_flyer(object, either_sprite(g, 3, 42), 1);
    } else if (roll <= 6) {
        become(object, KIND_SLOW_WALKER, 2, 2);
    } else if (roll <= 8) {
        become(object, KIND_SLOW_WALKER, either_sprite(g, 7, 38), 2);
    } else {
        become_ball(g, object, 8);
    }
}

static void choose_for_levels_5_to_7(struct game *g, struct object *object)
{
    uint16_t roll = random_below(&g->random_seed, 10);
    if (roll <= 5) {
        become_flyer(object, 12, 1);
    } else if (roll <= 8) {
        become_bomber(object, 10);
    } else {
        become_hopper(g, object);
    }
}

static void choose_for_levels_9_to_11(struct game *g, struct object *object)
{
    uint16_t roll = random_below(&g->random_seed, 10);
    if (roll <= 4) {
        become(object, KIND_FAST_WALKER, 14, 3);
    } else if (roll <= 8) {
        become_bomber(object, 35);
    } else {
        become_ball(g, object, 28);
    }
}

static void choose_for_levels_13_to_15(struct game *g, struct object *object)
{
    uint16_t roll = random_below(&g->random_seed, 10);
    if (roll <= 4) {
        become(object, KIND_SLOW_WALKER, 33, 2);
    } else if (roll <= 6) {
        become_ball(g, object, 8);
    } else if (roll <= 8) {
        become_flyer(object, either_sprite(g, 3, 42), 1);
    } else {
        become(object, KIND_HOMING_FLYER, 19, 4);
    }
}

static void choose_for_levels_17_to_19(struct game *g, struct object *object)
{
    uint16_t roll = random_below(&g->random_seed, 13);
    if (roll <= 1) {
        become_flyer(object, 12, 1);
    } else if (roll <= 5) {
        become_flyer(object, 43, 2);
    } else if (roll <= 8) {
        become_bomber(object, either_sprite(g, 10, 35));
    } else if (roll == 9) {
        become_hopper(g, object);
    } else if (roll == 10) {
        become(object, KIND_CHASE_HOPPER, 29, 6);
    } else {
        become(object, KIND_HOMING_FLYER, 19, 4);
    }
}

static void choose_enemy(struct game *g, struct object *object)
{
    if (g->level >= 2 && g->level <= 4) {
        choose_for_levels_2_to_4(g, object);
    } else if (g->level >= 5 && g->level <= 7) {
        choose_for_levels_5_to_7(g, object);
    } else if (g->level >= 9 && g->level <= 11) {
        choose_for_levels_9_to_11(g, object);
    } else if (g->level >= 13 && g->level <= 15) {
        choose_for_levels_13_to_15(g, object);
    } else if (g->level >= 17 && g->level <= 19) {
        choose_for_levels_17_to_19(g, object);
    }
}

/* Whether the last object is outside the level or inside its walls. */
static bool is_place_taken(struct game *g)
{
    const struct object *object = &g->objects[g->object_count];
    const struct sprite_frame *frame = game_sprite_frame(g, object->sprite, 1);

    if (object->x / 2 > g->map.width || object->x < 0) {
        return true;
    }
    g->block_count = 0;
    coll_add_map_blocks_around(g, g->object_count);
    for (int i = 1; i <= g->block_count; i++) {
        const struct block *block = &g->blocks[i];
        if (block->left <= object->x + frame->cols - 1 && block->right >= object->x &&
            block->top <= object->y + frame->rows - 1 && block->bottom >= object->y) {
            return true;
        }
    }
    return false;
}

/* obj_TrySpawnRandomEnemy, EMONKEY 1000:25b7. The order of the random draws matters. */
void obj_try_spawn_random_enemy(struct game *g)
{
    if (g->spawn_rate == NO_SPAWNS || random_below(&g->random_seed, g->spawn_rate) != 0) {
        return;
    }
    if (g->object_count >= SPAWN_LIMIT) {
        return;
    }
    g->object_count++;

    struct object *object = &g->objects[g->object_count];
    object->dx = 0;
    object->dy = 0;
    object->frame = 1;
    object->x = (int16_t)(random_below(&g->random_seed, 2) * 28 + g->scroll_x - 4);
    object->y = (int16_t)random_below(&g->random_seed, 140);
    object->persistent = false;
    object->id = game_new_id(g);
    choose_enemy(g, object);
    if (is_place_taken(g)) {
        g->object_count--;
    }
}
