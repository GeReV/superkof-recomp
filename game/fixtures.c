#include "game/fixtures.h"

#include "game/collision.h"
#include "game/object.h"

void update_patroller(struct game *g, int index)
{
    struct object *object = &g->objects[index];

    coll_add_map_blocks_around(g, index);
    if (object->dx < 0) {
        object->frame = (uint8_t)(object->frame < 3 ? object->frame + 1 : 1);
    } else {
        object->frame = (uint8_t)(object->frame > 3 && object->frame < 6 ? object->frame + 1 : 4);
    }
    object->saved_dx = object->dx;
    obj_move_x_collide(g, object);
    if (object->saved_dx == 0) {
        object->saved_dx = -2;
    }
    if (object->dx == 0) {
        object->dx = (int8_t)-object->saved_dx;
    }
}

void update_bouncing_blob(struct game *g, int index)
{
    enum { PIT_Y = 165 };
    struct object *object = &g->objects[index];

    object->frame++;
    if (object->frame > g->assets->sprites[object->sprite].frame_count) {
        object->frame = 1;
    }
    object->dy = (int8_t)(object->dy + (object->dy < 0 ? 1 : 2));
    if (object->y > PIT_Y) {
        object->dy = -14;
    }
    obj_move_y_collide(g, object);
}

/* Neighbouring fixtures start one update apart. */
static bool is_start_time(const struct game *g, int index, int period)
{
    return (uint16_t)(index + g->frame_counter) % period == 0;
}

void update_growing_fixture(struct game *g, int index)
{
    struct object *object = &g->objects[index];

    if (object->frame > 1) {
        object->frame++;
        if (object->frame > g->assets->sprites[object->sprite].frame_count) {
            object->frame = 1;
        }
    }
    if (is_start_time(g, index, 10)) {
        object->frame = 2;
    }
    object->y = (int16_t)(object->base_y - game_object_frame(g, object)->rows); /* grows from the floor up */
}

void update_ping_pong_fixture(struct game *g, int index)
{
    struct object *object = &g->objects[index];

    switch (object->frame) {
    case 1:
        if (is_start_time(g, index, 12)) {
            object->frame = 2;
            object->aux = 0;
        }
        break;
    case 2:
        object->frame = object->aux == 1 ? 1 : 3;
        break;
    case 3:
        object->frame = 2;
        object->aux = 1;
        break;
    default:
        break;
    }
}
