/* superkof: the game.
 *
 *   superkof [--original] [--fps N] [--assets DIR]
 *
 * --original starts without improvements. F9 switches between the original and the improved game at any time, F8
 * smooth motion and F6 between 30 and 60 pictures a second. --fps sets another number, 10 to 500.
 *
 * High scores are kept in score.dat in the current folder. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef SUPERKOF_USE_SDL_MAIN
#include <SDL3/SDL_main.h>
#endif

#include "app/find_assets.h"
#include "game/game.h"
#include "game/level_data.h"
#include "host/host.h"

static bool parse_fps(const char *text, unsigned *fps)
{
    char *end;
    long value = strtol(text, &end, 10);

    if (end == text || *end != '\0' || value < MIN_FPS || value > MAX_FPS) {
        return false;
    }
    *fps = (unsigned)value;
    return true;
}

static bool parse_arguments(int argc, char **argv, const char **assets_directory, struct game_options *options)
{
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--original") == 0) {
            options->original = true;
        } else if (strcmp(argv[i], "--fps") == 0 && i + 1 < argc) {
            if (!parse_fps(argv[++i], &options->fps)) {
                return false;
            }
        } else if (strcmp(argv[i], "--assets") == 0 && i + 1 < argc) {
            *assets_directory = argv[++i];
        } else {
            return false;
        }
    }
    return true;
}

static int fail(const char *error, struct assets *assets)
{
    host_show_error(error);
    assets_free(assets);
    return 1;
}

int main(int argc, char **argv)
{
    const char *assets_directory = NULL;
    struct game_options options;
    memset(&options, 0, sizeof options);
    options.smooth = true;
    options.quick = true;
    if (!parse_arguments(argc, argv, &assets_directory, &options)) {
        fprintf(stderr, "usage: superkof [--original] [--fps N] [--assets DIR]\n");
        return 2;
    }
    if (assets_directory == NULL) {
        assets_directory = find_assets();
    }
    if (assets_directory == NULL) {
        return 1;
    }

    char error[512];
    host_show_loading();
    struct assets *assets = assets_load(assets_directory, level_tile_set, error, sizeof error);
    if (assets == NULL || !game_check_assets(assets, error, sizeof error)) {
        return fail(error, assets);
    }
    if (!host_init("Super Kof", error, sizeof error)) {
        return fail(error, assets);
    }
    atexit(host_shutdown); /* the game leaves with exit() from wherever it is */

    options.seed = (uint32_t)time(NULL);
    options.score_path = "score.dat";
    options.key_repeat = true;
    game_run(assets, &options);
    return 0;
}
