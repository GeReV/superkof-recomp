/* host.h: all that the game knows about the machine it runs on. */
#ifndef SUPERKOF_HOST_HOST_H
#define SUPERKOF_HOST_HOST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum host_event_type {
    HOST_EVENT_KEY_DOWN,
    HOST_EVENT_KEY_UP,
    HOST_EVENT_QUIT
} host_event_type_t;

typedef struct host_event {
    host_event_type_t type;
    uint8_t scan_code; /* PC set 1, for key events. Hosts never send repeats. */
} host_event_t;

/* Sound is measured in clocks of the PC's timer chip. A tick of the 18.2 Hz clock has 65536. */
enum {
    HOST_SOUND_CLOCKS = 1193182 /* a second */,
    HOST_MAX_TONES = 192
};

/* A square wave of HOST_SOUND_CLOCKS / divisor Hz; divisor 0 is silence. A sweep adds "step" to the divisor
 * "steps" - 1 times, and each divisor lasts step_clocks. A plain tone has 1 step. */
typedef struct host_tone {
    uint16_t divisor;
    int16_t step;
    uint16_t steps;
    uint32_t step_clocks;
} host_tone_t;

/* Opens the screen. On failure returns false and fills error. */
bool host_init(const char *title, char *error, size_t error_size);
void host_shutdown(void);

/* Shows a 320x200 image of colour numbers. May wait for the display to be ready for the next picture. */
void host_present(const uint8_t *pixels, const uint8_t rgb[256][3]);

/* How many pictures a second the game means to show. Returns the display's refresh rate if host_present will wait for
 * the display, or 0 if the caller has to keep the pace itself. */
unsigned host_set_frame_rate(unsigned fps);

/* Takes the next event; false when none is waiting. */
bool host_poll_event(host_event_t *event);

/* Milliseconds since some fixed moment; wraps around. */
uint32_t host_time_ms(void);
void host_sleep_ms(unsigned ms);

/* Plays the tones at once, in place of what was playing. The host copies them; at most HOST_MAX_TONES. Goes on by
 * itself, whatever the game does. Nothing happens on a machine without sound. */
void host_play_sound(const host_tone_t *tones, int count, bool repeat);
void host_stop_sound(void);

/* Soft: plain tones fade in and out for a moment, where the PC's speaker clicks. Also changes what plays already. A
 * host that cannot do it does nothing. */
void host_soften_sound(bool soft);

/* The program's own folder, ending in a separator, or "" if unknown. Works before host_init. */
const char *host_program_directory(void);

/* The art is about to be loaded, before host_init. A host on which this takes seconds says so. */
void host_show_loading(void);

/* Tells the user about a fatal problem. Works before host_init. */
void host_show_error(const char *message);

#endif
