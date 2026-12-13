/* frames.c: looking up and checking the art. Apart from game.c, so that tests and the viewer need no host. */
#include <stdio.h>

#include "game/game.h"
#include "game/level_data.h"

const struct sprite_frame *game_sprite_frame(const struct game *g, int sprite, int frame)
{
    static const struct sprite_frame empty;

    if (sprite < 0 || sprite >= SPRITE_COUNT) {
        return &empty;
    }
    if (frame < 1 || frame > g->assets->sprites[sprite].frame_count) {
        return &empty;
    }
    return &g->assets->sprites[sprite].frames[frame - 1];
}

const struct sprite_frame *game_object_frame(const struct game *g, const struct object *object)
{
    return game_sprite_frame(g, object->sprite, object->frame);
}

uint32_t game_new_id(struct game *g)
{
    if (g->next_id < ID_FIRST_FREE) { /* at the start, and after the numbers have run out */
        g->next_id = ID_FIRST_FREE;
    }
    return g->next_id++;
}

void game_draw_sprite(struct game *g, uint32_t id, const struct sprite_frame *frame, int x, int y, int offset_x,
                      int offset_y)
{
    struct scene_sprite sprite;

    render_sprite(&g->renderer, frame, x + offset_x, y + offset_y, g->scroll_x);
    sprite.id = id;
    sprite.frame = frame;
    sprite.x = x * COLUMN_W;
    sprite.y = y;
    sprite.offset_x = (int16_t)(offset_x * COLUMN_W);
    sprite.offset_y = (int16_t)offset_y;
    scene_add(&g->scenes, &sprite);
}

bool game_check_assets(const struct assets *assets, char *error, size_t error_size)
{
    for (int i = 0; i < SPRITE_COUNT; i++) {
        if (assets->sprites[i].frame_count != sprite_frame_counts[i]) {
            snprintf(error, error_size, "spr%02d: has %d frames, but the game needs exactly %d", i,
                     assets->sprites[i].frame_count, sprite_frame_counts[i]);
            return false;
        }
    }
    for (int i = 0; i < TILE_SET_COUNT; i++) {
        if (assets->tile_sets[i].tile_count != tile_counts[i]) {
            snprintf(error, error_size, "set%d: has %d tiles, but the game needs exactly %d", i + 1,
                     assets->tile_sets[i].tile_count, tile_counts[i]);
            return false;
        }
    }
    return true;
}
