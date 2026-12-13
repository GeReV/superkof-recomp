#include "game/setup.h"

#include "game/level_data.h"
#include "game/object.h"
#include "game/sound.h"

/* map_PatchLevel8AfterBoss, EMONKEY 1000:1321 */
void map_patch_level_8_after_boss(struct game *g)
{
    enum { TILE_OPEN = 0x22 };

    g->map.tiles[16][6] = TILE_OPEN;
    g->map.tiles[16][7] = TILE_OPEN;
    g->map.tiles[17][6] = TILE_OPEN;
    g->map.tiles[17][7] = TILE_OPEN;
    g->map.tiles[15][7] = TILE_OPEN;
}

/* lvl_AddParallaxLayer, EMONKEY 1000:101e */
static void add_parallax_layer(struct game *g, int16_t base_x, int16_t y, uint8_t sprite)
{
    struct parallax_layer *layer = &g->parallax[g->parallax_count++];
    layer->base_x = base_x;
    layer->y = y;
    layer->sprite = sprite;
}

static void place_objects(struct game *g)
{
    for (int i = 0; i < PLACEMENT_COUNT; i++) {
        const struct placement *place = &placements[i];
        if (place->level != g->level || (place->flag != 0 && !g->present[place->flag])) {
            continue;
        }
        obj_spawn(g, place->x, place->y, place->frame, place->sprite, (enum object_kind)place->kind, place->hp);

        struct object *object = &g->objects[g->object_count];
        object->persistent = true;
        object->aux = place->aux;
        if (place->base_y != 0) {
            object->base_y = place->base_y;
        }
    }
}

/* lvl_SetupLevel, EMONKEY 1000:5dab */
void lvl_setup_level(struct game *g)
{
    sound_stop_tune(g);
    g->parallax_count = 0;
    g->objects[PLAYER].dx = 0;
    g->objects[PLAYER].dy = 0;
    g->object_count = 1;

    g->spawn_rate = level_spawn_rate[g->level - 1];
    g->tile_set = &g->assets->tile_sets[level_tile_set[g->level - 1]];
    g->map = g->assets->levels[g->level - 1];

    if (g->level == 3) {
        enum { SPRITE_CLOUD = 4 };
        add_parallax_layer(g, 40, 20, SPRITE_CLOUD);
        add_parallax_layer(g, 45, 10, SPRITE_CLOUD);
        add_parallax_layer(g, 88, 20, SPRITE_CLOUD);
        add_parallax_layer(g, 90, 10, SPRITE_CLOUD);
    }
    place_objects(g);
    if (g->level == 8 && !g->present[PRESENT_BOSS_L8]) {
        map_patch_level_8_after_boss(g);
    }
}
