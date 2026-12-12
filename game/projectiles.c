#include "game/projectiles.h"

#include "game/object.h"
#include "game/sound.h"

static bool can_be_shot(int8_t kind)
{
    switch (kind) {
    case KIND_DYING:
    case KIND_PLAYER_DEAD:
    case KIND_ITEM:
    case KIND_BOMB:
    case KIND_DOOR:
        return false;
    default:
        return true;
    }
}

/* A flying shot also reaches one column behind it: where it was at the last update. */
static bool hits(const struct game *g, const struct shot *shot, const struct object *target)
{
    const struct sprite_frame *frame = game_object_frame(g, target);
    int left = shot->x;
    int right = shot->x;

    if (shot->dx > 0) {
        left = shot->x - 1;
        right = shot->x + 1;
    } else if (shot->dx < 0) {
        right = shot->x + 2;
    }
    return can_be_shot(target->kind) && target->x <= right && target->x + frame->cols - 1 >= left &&
           target->y <= shot->y + 11 && target->y + frame->rows - 1 >= shot->y;
}

static int find_target(const struct game *g, const struct shot *shot)
{
    for (int i = g->object_count; i > PLAYER; i--) {
        if (hits(g, shot, &g->objects[i])) {
            return i;
        }
    }
    return 0;
}

static void delete_shot(struct game *g, int index)
{
    g->shot_count--;
    g->shots[index] = g->shots[g->shot_count];
}

/* obj_UpdateProjectiles, EMONKEY 1000:1f25 */
void obj_update_projectiles(struct game *g)
{
    for (int i = g->shot_count - 1; i >= 0; i--) {
        struct shot *shot = &g->shots[i];
        const struct sprite_frame *image = &g->assets->projectiles[shot->image + g->renderer.draw_page];
        render_sprite(&g->renderer, image, shot->x, shot->y, g->scroll_x);

        int target = find_target(g, shot);
        if (target != 0) {
            obj_hit_and_score(g, target, 1);
            delete_shot(g, i);
            sound_queue_effect(g, SOUND_HIT);
            continue;
        }
        shot->x = (int16_t)(shot->x + shot->dx);
        shot->y = (int16_t)(shot->y + shot->dy);
        if (shot->x < g->scroll_x - 1 || shot->x - g->scroll_x > 24 || shot->y < -16) {
            delete_shot(g, i);
        }
    }
}
