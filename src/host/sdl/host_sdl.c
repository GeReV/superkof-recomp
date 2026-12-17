#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "host/host.h"
#include "host/sdl/scan_codes.h"
#include "host/sdl/sound_sdl.h"

enum {
    IMAGE_W = 320,
    IMAGE_H = 200,
    SHOWN_W = 320,
    SHOWN_H = 240 /* the original's pixels were taller than wide */
};

static SDL_Window *window;
static SDL_Renderer *sdl_renderer;
static SDL_Texture *texture;

/* Three times the image size, more on displays the user has scaled up, less where that does not fit. */
static float window_scale(void)
{
    SDL_DisplayID display = SDL_GetPrimaryDisplay();
    float scale = 3.0f * SDL_max(SDL_GetDisplayContentScale(display), 1.0f);
    SDL_Rect usable;
    if (SDL_GetDisplayUsableBounds(display, &usable)) {
        float fit = 0.9f * SDL_min((float)usable.w / SHOWN_W, (float)usable.h / SHOWN_H);
        scale = SDL_max(SDL_min(scale, fit), 1.0f);
    }
    return scale;
}

static bool open_window(const char *title)
{
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        return false;
    }
    float scale = window_scale();
    window = SDL_CreateWindow(title, (int)(SHOWN_W * scale), (int)(SHOWN_H * scale),
                              SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (window == NULL) {
        return false;
    }
    sdl_renderer = SDL_CreateRenderer(window, NULL);
    if (sdl_renderer == NULL ||
        !SDL_SetRenderLogicalPresentation(sdl_renderer, SHOWN_W, SHOWN_H, SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
        return false;
    }
    texture = SDL_CreateTexture(sdl_renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, IMAGE_W, IMAGE_H);
    return texture != NULL && SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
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
    sound_sdl_close();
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

unsigned host_set_frame_rate(unsigned fps)
{
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    unsigned refresh = mode != NULL ? (unsigned)(mode->refresh_rate + 0.5f) : 0;

    if (fps <= refresh && SDL_SetRenderVSync(sdl_renderer, 1)) {
        return refresh;
    }
    SDL_SetRenderVSync(sdl_renderer, SDL_RENDERER_VSYNC_DISABLED);
    return 0;
}

void host_present(const uint8_t *pixels, const uint8_t rgb[256][3])
{
    void *target;
    int pitch;
    if (SDL_LockTexture(texture, NULL, &target, &pitch)) {
        for (int y = 0; y < IMAGE_H; y++) {
            uint32_t *row = (uint32_t *)((uint8_t *)target + (size_t)y * pitch);
            for (int x = 0; x < IMAGE_W; x++) {
                const uint8_t *color = rgb[pixels[y * IMAGE_W + x]];
                row[x] = 0xFF000000u | (uint32_t)color[0] << 16 | (uint32_t)color[1] << 8 | color[2];
            }
        }
        SDL_UnlockTexture(texture);
    }
    SDL_SetRenderDrawColor(sdl_renderer, 0, 0, 0, 255);
    SDL_RenderClear(sdl_renderer);
    SDL_RenderTexture(sdl_renderer, texture, NULL, NULL);
    SDL_RenderPresent(sdl_renderer);
}

bool host_poll_event(host_event_t *event)
{
    SDL_Event sdl_event;
    while (SDL_PollEvent(&sdl_event)) {
        if (sdl_event.type == SDL_EVENT_QUIT) {
            event->type = HOST_EVENT_QUIT;
            event->scan_code = 0;
            return true;
        }
        if ((sdl_event.type != SDL_EVENT_KEY_DOWN && sdl_event.type != SDL_EVENT_KEY_UP) || sdl_event.key.repeat) {
            continue;
        }
        uint8_t scan_code = scan_code_from_sdl(sdl_event.key.scancode);
        if (scan_code != 0) {
            event->type = sdl_event.key.down ? HOST_EVENT_KEY_DOWN : HOST_EVENT_KEY_UP;
            event->scan_code = scan_code;
            return true;
        }
    }
    return false;
}

uint32_t host_time_ms(void)
{
    return (uint32_t)SDL_GetTicks();
}

void host_sleep_ms(unsigned ms)
{
    SDL_Delay(ms);
}

const char *host_program_directory(void)
{
    const char *directory = SDL_GetBasePath(); /* SDL keeps and owns it */
    return directory != NULL ? directory : "";
}

void host_show_loading(void)
{
}

void host_show_error(const char *message)
{
    const char *driver = SDL_GetHint(SDL_HINT_VIDEO_DRIVER);
    fprintf(stderr, "superkof: %s\n", message);
    if (driver == NULL || strcmp(driver, "dummy") != 0) { /* no box when running without a screen */
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Super Kof", message, window);
    }
}
