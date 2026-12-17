#include "host/headless/host_headless.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MAX_EVENTS = 256
};

typedef struct timed_event {
    host_event_t event;
    uint32_t at_ms;
} timed_event_t;

static timed_event_t events[MAX_EVENTS];
static int event_count;
static uint32_t now_ms;
static uint32_t time_limit_ms = 60u * 60u * 1000u;
static int present_count, shutdown_count;
static uint8_t last_pixels[320 * 200];
static void (*present_callback)(void);
static void (*sound_callback)(const host_tone_t *tones, int count, bool repeat);
static bool soft_sound;
static uint32_t present_time_ms;
static unsigned refresh_rate;

void headless_push(host_event_type_t type, uint8_t scan_code, uint32_t delay_ms)
{
    assert(event_count < MAX_EVENTS);
    events[event_count].event.type = type;
    events[event_count].event.scan_code = scan_code;
    events[event_count].at_ms = now_ms + delay_ms;
    event_count++;
}

void headless_advance(uint32_t ms)
{
    now_ms += ms;
}

void headless_set_time_limit(uint32_t ms)
{
    time_limit_ms = ms;
}

int headless_present_count(void)
{
    return present_count;
}

const uint8_t *headless_last_pixels(void)
{
    return present_count > 0 ? last_pixels : NULL;
}

void headless_on_present(void (*callback)(void))
{
    present_callback = callback;
}

void headless_on_sound(void (*callback)(const host_tone_t *tones, int count, bool repeat))
{
    sound_callback = callback;
}

void headless_set_present_time(uint32_t ms)
{
    present_time_ms = ms;
}

void headless_set_refresh_rate(unsigned rate)
{
    refresh_rate = rate;
}

int headless_shutdown_count(void)
{
    return shutdown_count;
}

/* NOLINTNEXTLINE(readability-non-const-parameter): host.h declares it for every host; the others write the error */
bool host_init(const char *title, char *error, size_t error_size)
{
    (void)title;
    (void)error;
    (void)error_size;
    return true;
}

void host_shutdown(void)
{
    shutdown_count++;
}

unsigned host_set_frame_rate(unsigned fps)
{
    return fps <= refresh_rate ? refresh_rate : 0;
}

void host_present(const uint8_t *pixels, const uint8_t rgb[256][3])
{
    (void)rgb;
    memcpy(last_pixels, pixels, sizeof last_pixels);
    present_count++;
    now_ms += present_time_ms;
    if (refresh_rate > 0) {
        uint64_t refresh = (uint64_t)now_ms * refresh_rate / 1000 + 1;
        now_ms = (uint32_t)((refresh * 1000 + refresh_rate - 1) / refresh_rate);
    }
    if (present_callback != NULL) {
        present_callback();
    }
}

bool host_poll_event(host_event_t *event)
{
    if (event_count == 0 || events[0].at_ms > now_ms) {
        return false;
    }
    *event = events[0].event;
    event_count--;
    for (int i = 0; i < event_count; i++) {
        events[i] = events[i + 1];
    }
    return true;
}

uint32_t host_time_ms(void)
{
    return now_ms;
}

void host_sleep_ms(unsigned ms)
{
    now_ms += ms;
    if (now_ms > time_limit_ms) {
        fprintf(stderr, "headless host: time limit reached\n");
        exit(4);
    }
}

void host_play_sound(const host_tone_t *tones, int count, bool repeat)
{
    if (sound_callback != NULL) {
        sound_callback(tones, count, repeat);
    }
}

void host_stop_sound(void)
{
    host_play_sound(NULL, 0, false);
}

void host_soften_sound(bool soft)
{
    soft_sound = soft;
}

bool headless_sound_is_soft(void)
{
    return soft_sound;
}

const char *host_program_directory(void)
{
    return "";
}

void host_show_loading(void)
{
}

void host_show_error(const char *message)
{
    fprintf(stderr, "%s\n", message);
}
