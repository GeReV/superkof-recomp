#include <SDL.h>
#include <stdio.h>
#include <string.h>

#include "host/host.h"
#include "host/sdl/scan_codes.h"

enum { IMAGE_W = 320, IMAGE_H = 200, SHOWN_W = 320, SHOWN_H = 240 /* the original's pixels were taller than wide */ };

static SDL_Window *window;
static SDL_Renderer *sdl_renderer;
static SDL_Texture *texture;

static bool open_window(const char *title)
{
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        return false;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    window = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, SHOWN_W * 3, SHOWN_H * 3,
                              SDL_WINDOW_RESIZABLE);
    if (window == NULL) {
        return false;
    }
    sdl_renderer = SDL_CreateRenderer(window, -1, 0);
    if (sdl_renderer == NULL || SDL_RenderSetLogicalSize(sdl_renderer, SHOWN_W, SHOWN_H) != 0) {
        return false;
    }
    texture = SDL_CreateTexture(sdl_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, IMAGE_W, IMAGE_H);
    return texture != NULL;
}

bool host_init(const char *title, char *error, size_t error_size)
{
    if (!open_window(title)) {
        snprintf(error, error_size, "cannot open a window: %s", SDL_GetError());
        host_shutdown();
        return false;
    }
    return true;
}

void host_shutdown(void)
{
    if (texture != NULL) {
        SDL_DestroyTexture(texture);
        texture = NULL;
    }
    if (sdl_renderer != NULL) {
        SDL_DestroyRenderer(sdl_renderer);
        sdl_renderer = NULL;
    }
    if (window != NULL) {
        SDL_DestroyWindow(window);
        window = NULL;
    }
    SDL_Quit();
}

void host_present(const uint8_t *pixels, const uint8_t rgb[256][3])
{
    void *target;
    int pitch;
    if (SDL_LockTexture(texture, NULL, &target, &pitch) == 0) {
        for (int y = 0; y < IMAGE_H; y++) {
            uint32_t *row = (uint32_t *)((uint8_t *)target + y * pitch);
            for (int x = 0; x < IMAGE_W; x++) {
                const uint8_t *color = rgb[pixels[y * IMAGE_W + x]];
                row[x] = 0xFF000000u | (uint32_t)color[0] << 16 | (uint32_t)color[1] << 8 | color[2];
            }
        }
        SDL_UnlockTexture(texture);
    }
    SDL_SetRenderDrawColor(sdl_renderer, 0, 0, 0, 255);
    SDL_RenderClear(sdl_renderer);
    SDL_RenderCopy(sdl_renderer, texture, NULL, NULL);
    SDL_RenderPresent(sdl_renderer);
}

bool host_poll_event(struct host_event *event)
{
    SDL_Event sdl_event;
    while (SDL_PollEvent(&sdl_event)) {
        if (sdl_event.type == SDL_QUIT) {
            event->type = HOST_EVENT_QUIT;
            event->scan_code = 0;
            return true;
        }
        if ((sdl_event.type != SDL_KEYDOWN && sdl_event.type != SDL_KEYUP) || sdl_event.key.repeat != 0) {
            continue;
        }
        uint8_t scan_code = scan_code_from_sdl(sdl_event.key.keysym.scancode);
        if (scan_code != 0) {
            event->type = sdl_event.type == SDL_KEYDOWN ? HOST_EVENT_KEY_DOWN : HOST_EVENT_KEY_UP;
            event->scan_code = scan_code;
            return true;
        }
    }
    return false;
}

uint32_t host_time_ms(void)
{
    return SDL_GetTicks();
}

void host_sleep_ms(unsigned ms)
{
    SDL_Delay(ms);
}

const char *host_program_directory(void)
{
    static char *directory;
    if (directory == NULL) {
        directory = SDL_GetBasePath();
    }
    return directory != NULL ? directory : "";
}

void host_show_error(const char *message)
{
    const char *driver = SDL_getenv("SDL_VIDEODRIVER");
    fprintf(stderr, "superkof: %s\n", message);
    if (driver == NULL || strcmp(driver, "dummy") != 0) { /* no box when running without a screen */
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Super Kof", message, window);
    }
}
