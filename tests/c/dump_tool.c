/* dump_tool: print loaded images or rendered levels as raw bytes, for tests/tools/test_c_assets.py.
 *
 *   dump_tool ASSETS image KIND INDEX FRAME    KIND: sprite, projectile, digit, picture, tile1 .. tile6
 *   dump_tool ASSETS level N SCROLL COUNTER    the 192x160 playfield of level N (1 to 20)
 *
 * Output: a line "WIDTH HEIGHT", then one byte per pixel. Exit: 0 printed, 1 load error, 2 usage. */
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "game/level_data.h"
#include "render/render.h"

/* A whole decimal number in the range of int, or false. */
static bool parse_int(const char *text, int *value)
{
    char *end;

    errno = 0;
    long number = strtol(text, &end, 10);
    if (end == text || *end != '\0' || errno != 0) {
        return false;
    }

#if LONG_MAX > INT_MAX /* where long is as wide as int, every number fits */
    if (number < INT_MIN || number > INT_MAX) {
        return false;
    }
#endif

    *value = (int)number;
    return true;
}

static int print_view(const image_view_t *view)
{
    printf("%d %d\n", view->width, view->height);
    for (int y = 0; y < view->height; y++) {
        fwrite(view->pixels + (size_t)y * view->stride, 1, (size_t)view->width, stdout);
    }
    return 0;
}

static const image_view_t *find_view(const assets_t *assets, const char *kind, int index, int frame)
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
        const tile_set_t *set = &assets->tile_sets[kind[4] - '1'];
        if (index < set->tile_count && frame < set->tiles[index].frame_count) {
            return &set->tiles[index].frames[frame];
        }
    }
    return NULL;
}

static int print_level(const assets_t *assets, int number, int scroll_x, int frame_counter)
{
    static renderer_t renderer;
    if (number < 1 || number > LEVEL_COUNT) {
        return 2;
    }
    const level_map_t *map = &assets->levels[number - 1];
    if (scroll_x < 0 || scroll_x > (map->width - MIN_MAP_COLS) * 2) {
        return 2;
    }
    render_init(&renderer);
    render_playfield(&renderer, &assets->tile_sets[level_tile_set[number - 1]], map, scroll_x, (unsigned)frame_counter);

    image_view_t view;
    view.pixels = render_shown_pixels(&renderer) + (size_t)PLAYFIELD_Y * SCREEN_W + PLAYFIELD_X;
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
    assets_t *assets = assets_load(argv[1], level_tile_set, error, sizeof error);
    if (assets == NULL) {
        fprintf(stderr, "dump_tool: %s\n", error);
        return 1;
    }

    int result = 2;
    int a = 0, b = 0, c = 0;
    if (strcmp(argv[2], "image") == 0 && parse_int(argv[4], &a) && parse_int(argv[5], &b)) {
        const image_view_t *view = find_view(assets, argv[3], a, b);
        if (view != NULL) {
            result = print_view(view);
        }
    } else if (strcmp(argv[2], "level") == 0 && parse_int(argv[3], &a) && parse_int(argv[4], &b) &&
               parse_int(argv[5], &c)) {
        result = print_level(assets, a, b, c);
    }
    if (result == 2) {
        fprintf(stderr, "dump_tool: no such image or level\n");
    }
    assets_free(assets);
    return result;
}
