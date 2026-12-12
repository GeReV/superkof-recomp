/* dump_tool: print loaded images or rendered levels as raw bytes, for tests/tools/test_c_assets.py.
 *
 *   dump_tool ASSETS image KIND INDEX FRAME    KIND: sprite, projectile, digit, picture, tile1 .. tile6
 *   dump_tool ASSETS level N SCROLL COUNTER    the 192x160 playfield of level N (1 to 20)
 *
 * Output: a line "WIDTH HEIGHT", then one byte per pixel. Exit: 0 printed, 1 load error, 2 usage. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "game/level_data.h"
#include "render/render.h"

static int print_view(const struct image_view *view)
{
    printf("%d %d\n", view->width, view->height);
    for (int y = 0; y < view->height; y++) {
        fwrite(view->pixels + y * view->stride, 1, (size_t)view->width, stdout);
    }
    return 0;
}

static const struct image_view *find_view(const struct assets *assets, const char *kind, int index, int frame)
{
    if (index < 0 || frame < 0) {
        return NULL;
    }
    if (strcmp(kind, "sprite") == 0 && index < SPRITE_COUNT && frame < assets->sprites[index].frame_count) {
        return &assets->sprites[index].frames[frame].view;
    }
    if (strcmp(kind, "projectile") == 0 && index < PROJECTILE_COUNT) {
        return &assets->projectiles[index].view;
    }
    if (strcmp(kind, "digit") == 0 && index < DIGIT_COUNT) {
        return &assets->digits[index].view;
    }
    if (strcmp(kind, "picture") == 0 && index < PICTURE_COUNT) {
        return &assets->pictures[index];
    }
    if (strncmp(kind, "tile", 4) == 0 && kind[4] >= '1' && kind[4] <= '6') {
        const struct tile_set *set = &assets->tile_sets[kind[4] - '1'];
        if (index < set->tile_count && frame < set->tiles[index].frame_count) {
            return &set->tiles[index].frames[frame];
        }
    }
    return NULL;
}

static int print_level(const struct assets *assets, int number, int scroll_x, int frame_counter)
{
    static struct renderer renderer;
    if (number < 1 || number > LEVEL_COUNT) {
        return 2;
    }
    const struct level_map *map = &assets->levels[number - 1];
    if (scroll_x < 0 || scroll_x > (map->width - MIN_MAP_COLS) * 2) {
        return 2;
    }
    render_init(&renderer);
    render_playfield(&renderer, &assets->tile_sets[level_tile_set[number - 1]], map, scroll_x,
                     (unsigned)frame_counter);

    struct image_view view;
    view.pixels = render_shown_pixels(&renderer) + PLAYFIELD_Y * SCREEN_W + PLAYFIELD_X;
    view.stride = SCREEN_W;
    view.width = PLAYFIELD_W;
    view.height = PLAYFIELD_H;
    return print_view(&view);
}

int main(int argc, char **argv)
{
    if (argc != 6) {
        fprintf(stderr, "usage: dump_tool ASSETS image KIND INDEX FRAME | level N SCROLL COUNTER\n");
        return 2;
    }
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif

    char error[512];
    struct assets *assets = assets_load(argv[1], level_tile_set, error, sizeof error);
    if (assets == NULL) {
        fprintf(stderr, "dump_tool: %s\n", error);
        return 1;
    }

    int result = 2;
    if (strcmp(argv[2], "image") == 0) {
        const struct image_view *view = find_view(assets, argv[3], atoi(argv[4]), atoi(argv[5]));
        if (view != NULL) {
            result = print_view(view);
        }
    } else if (strcmp(argv[2], "level") == 0) {
        result = print_level(assets, atoi(argv[3]), atoi(argv[4]), atoi(argv[5]));
    }
    if (result == 2) {
        fprintf(stderr, "dump_tool: no such image or level\n");
    }
    assets_free(assets);
    return result;
}
