/* superkof_view: look at the extracted levels.
 *
 *   superkof_view [--assets DIR] [LEVEL]
 *
 * Left and Right scroll, Up and Down change level, Esc quits. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef SUPERKOF_USE_SDL_MAIN
#include <SDL3/SDL_main.h>
#endif

#include "game/hud.h"
#include "game/level_data.h"
#include "host/host.h"
#include "render/render.h"

enum { KEY_ESCAPE = 1, KEY_UP = 72, KEY_LEFT = 75, KEY_RIGHT = 77, KEY_DOWN = 80 };
enum { FRAME_MS = 110, SCROLL_MS = 40, POLL_MS = 5, MAX_TEXT = 512 };

struct view {
    int level;         /* 0-based */
    int scroll_x;      /* in 8-pixel columns */
    int scroll_dir;    /* -1, 0 or 1 while an arrow key is held */
    unsigned frame_counter;
    bool quit;
};

static bool has_manifest(const char *directory)
{
    char path[MAX_TEXT];
    int length = snprintf(path, sizeof path, "%s/manifest.jsn", directory);
    FILE *file = length > 0 && length < MAX_TEXT ? fopen(path, "rb") : NULL;
    if (file == NULL) {
        return false;
    }
    fclose(file);
    return true;
}

/* Looks for the assets folder in the current folder, beside the program, and up to two folders above the program, which
 * is where it is for build/ and build/Release/. Returns NULL if there is none. */
static const char *find_assets(void)
{
    static const char *const near_program[] = {"assets", "../assets", "../../assets"};
    static char path[MAX_TEXT];
    if (has_manifest("assets")) {
        return "assets";
    }
    for (size_t i = 0; i < sizeof near_program / sizeof near_program[0]; i++) {
        int length = snprintf(path, sizeof path, "%s%s", host_program_directory(), near_program[i]);
        if (length > 0 && length < MAX_TEXT && has_manifest(path)) {
            return path;
        }
    }
    return NULL;
}

static void show_no_assets(void)
{
    char message[MAX_TEXT * 2];
    snprintf(message, sizeof message,
             "There is no assets folder in the current folder, nor in or up to two folders above\n%s\n\n"
             "Run tools/extract_assets to create it from your MONKEY.RSC, or name one with --assets DIR.",
             host_program_directory());
    host_show_error(message);
}

static bool parse_level(const char *text, int *level)
{
    char *end;
    long number = strtol(text, &end, 10);
    if (end == text || *end != '\0' || number < 1 || number > LEVEL_COUNT) {
        return false;
    }
    *level = (int)number - 1;
    return true;
}

static bool parse_arguments(int argc, char **argv, const char **assets_directory, int *level)
{
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--assets") == 0 && i + 1 < argc) {
            *assets_directory = argv[++i];
        } else if (!parse_level(argv[i], level)) {
            return false;
        }
    }
    return true;
}

static void change_level(struct view *view, int step)
{
    int level = view->level + step;
    if (level >= 0 && level < LEVEL_COUNT) {
        view->level = level;
        view->scroll_x = 0;
    }
}

static void scroll(struct view *view, const struct assets *assets)
{
    int last = (assets->levels[view->level].width - MIN_MAP_COLS) * 2;
    int scroll_x = view->scroll_x + view->scroll_dir;
    if (scroll_x >= 0 && scroll_x <= last) {
        view->scroll_x = scroll_x;
    }
}

static void handle_event(struct view *view, const struct assets *assets, const struct host_event *event)
{
    if (event->type == HOST_EVENT_QUIT) {
        view->quit = true;
        return;
    }
    if (event->scan_code == KEY_LEFT || event->scan_code == KEY_RIGHT) {
        int dir = event->scan_code == KEY_LEFT ? -1 : 1;
        if (event->type == HOST_EVENT_KEY_DOWN) {
            view->scroll_dir = dir;
            scroll(view, assets); /* at once, so a short tap always moves */
        } else if (view->scroll_dir == dir) {
            view->scroll_dir = 0;
        }
        return;
    }
    if (event->type != HOST_EVENT_KEY_DOWN) {
        return;
    }
    if (event->scan_code == KEY_ESCAPE) {
        view->quit = true;
    } else if (event->scan_code == KEY_UP) {
        change_level(view, 1);
    } else if (event->scan_code == KEY_DOWN) {
        change_level(view, -1);
    }
}

static void run(struct view *view, const struct assets *assets)
{
    static struct renderer renderer;
    render_init(&renderer);
    hud_draw_screen_layout(&renderer);

    uint32_t frame_start = host_time_ms(), scroll_start = frame_start;
    while (!view->quit) {
        struct host_event event;
        while (host_poll_event(&event)) {
            handle_event(view, assets, &event);
        }

        uint32_t now = host_time_ms();
        if (now - frame_start >= FRAME_MS) {
            frame_start = now;
            view->frame_counter++;
        }
        if (now - scroll_start >= SCROLL_MS) {
            scroll_start = now;
            scroll(view, assets);
        }

        render_set_draw_page(&renderer, (uint8_t)(1 - renderer.draw_page));
        render_playfield(&renderer, &assets->tile_sets[level_tile_set[view->level]], &assets->levels[view->level],
                         view->scroll_x, view->frame_counter);
        render_show_page(&renderer, renderer.draw_page);
        host_present(render_shown_pixels(&renderer), assets->palette.rgb);
        host_sleep_ms(POLL_MS);
    }
}

int main(int argc, char **argv)
{
    struct view view;
    const char *assets_directory = NULL;
    memset(&view, 0, sizeof view);
    if (!parse_arguments(argc, argv, &assets_directory, &view.level)) {
        fprintf(stderr, "usage: superkof_view [--assets DIR] [LEVEL]     LEVEL is 1 to %d\n", LEVEL_COUNT);
        return 2;
    }
    if (assets_directory == NULL) {
        assets_directory = find_assets();
    }
    if (assets_directory == NULL) {
        show_no_assets();
        return 1;
    }

    char error[MAX_TEXT];
    struct assets *assets = assets_load(assets_directory, level_tile_set, error, sizeof error);
    if (assets == NULL || !host_init("Super Kof: levels", error, sizeof error)) {
        host_show_error(error);
        assets_free(assets);
        return 1;
    }
    run(&view, assets);
    host_shutdown();
    assets_free(assets);
    return 0;
}
