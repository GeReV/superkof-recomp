/* superkof: the game.
 *
 *   superkof [--assets DIR]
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

static bool parse_arguments(int argc, char **argv, const char **assets_directory)
{
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--assets") != 0 || i + 1 >= argc) {
            return false;
        }
        *assets_directory = argv[++i];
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
    if (!parse_arguments(argc, argv, &assets_directory)) {
        fprintf(stderr, "usage: superkof [--assets DIR]\n");
        return 2;
    }
    if (assets_directory == NULL) {
        assets_directory = find_assets();
    }
    if (assets_directory == NULL) {
        return 1;
    }

    char error[512];
    struct assets *assets = assets_load(assets_directory, level_tile_set, error, sizeof error);
    if (assets == NULL || !game_check_assets(assets, error, sizeof error)) {
        return fail(error, assets);
    }
    if (!host_init("Super Kof", error, sizeof error)) {
        return fail(error, assets);
    }
    atexit(host_shutdown); /* the game leaves with exit() from wherever it is */

    struct game_options options;
    memset(&options, 0, sizeof options);
    options.seed = (uint32_t)time(NULL);
    options.score_path = "score.dat";
    options.key_repeat = true;
    game_run(assets, &options);
    return 0;
}
