/* superkof: the game.
 *
 *   superkof [--original] [--fps N] [--assets DIR] [--extract [RSC] [--force]]
 *
 * Without an assets folder, the game extracts one from MONKEY.RSC when it finds that (see find_assets.h). --extract
 * does it on purpose, from RSC or the MONKEY.RSC found, into --assets DIR or the folder beside the RSC, and then ends;
 * --force lets it replace an assets folder, edits and all.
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
#include "extract/extract.h"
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

typedef struct arguments {
    const char *assets_directory;
    bool extract;
    const char *rsc; /* NULL: the MONKEY.RSC found */
    bool force;
} arguments_t;

static bool parse_arguments(int argc, char **argv, arguments_t *arguments, game_options_t *options)
{
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--original") == 0) {
            options->original = true;
        } else if (strcmp(argv[i], "--fps") == 0 && i + 1 < argc) {
            if (!parse_fps(argv[++i], &options->fps)) {
                return false;
            }
        } else if (strcmp(argv[i], "--assets") == 0 && i + 1 < argc) {
            arguments->assets_directory = argv[++i];
        } else if (strcmp(argv[i], "--extract") == 0) {
            arguments->extract = true;
            if (i + 1 < argc && strncmp(argv[i + 1], "--", 2) != 0) {
                arguments->rsc = argv[++i];
            }
        } else if (strcmp(argv[i], "--force") == 0) {
            arguments->force = true;
        } else {
            return false;
        }
    }
    return !arguments->force || arguments->extract;
}

/* superkof --extract: writes the assets folder and ends. Errors go to stderr only. */
static int extract(const arguments_t *arguments)
{
    enum {
        MAX_PATH_LENGTH = 512
    };

    char rsc[MAX_PATH_LENGTH], assets[MAX_PATH_LENGTH], error[1024];

    if (arguments->rsc != NULL) {
        snprintf(rsc, sizeof rsc, "%s", arguments->rsc);
        assets_folder_for(rsc, assets, sizeof assets);
    } else if (!find_rsc(rsc, sizeof rsc, assets, sizeof assets)) {
        fprintf(stderr,
                "superkof: There is no MONKEY.RSC here, in orig/, beside the program or up to two folders above "
                "it. Name it: --extract PATH\n");
        return 1;
    }
    if (arguments->assets_directory != NULL) {
        snprintf(assets, sizeof assets, "%s", arguments->assets_directory);
    }
    if (!extract_assets(rsc, assets, arguments->force, error, sizeof error)) {
        fprintf(stderr, "superkof: %s\n", error); /* a command-line run: no message box */
        return 1;
    }
    printf("superkof: wrote %s\n", assets);
    return 0;
}

static int fail(const char *error, assets_t *assets)
{
    host_show_error(error);
    assets_free(assets);
    return 1;
}

int main(int argc, char **argv)
{
    arguments_t arguments;
    memset(&arguments, 0, sizeof arguments);
    game_options_t options;
    memset(&options, 0, sizeof options);
    options.smooth = true;
    options.quick = true;
    if (!parse_arguments(argc, argv, &arguments, &options)) {
        fprintf(stderr, "usage: superkof [--original] [--fps N] [--assets DIR] [--extract [RSC] [--force]]\n");
        return 2;
    }
    if (arguments.extract) {
        return extract(&arguments);
    }
    const char *assets_directory = arguments.assets_directory;
    if (assets_directory == NULL) {
        assets_directory = find_assets();
    }
    if (assets_directory == NULL) {
        return 1;
    }

    char error[512];
    host_show_loading();
    assets_t *assets = assets_load(assets_directory, level_tile_set, error, sizeof error);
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
