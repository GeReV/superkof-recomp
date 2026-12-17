/* host_dos.c: the game's host on a 386 or better with VGA, under DOS. */
#include <conio.h>
#include <dos.h>
#include <i86.h>
#include <process.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host/dos/keyboard_dos.h"
#include "host/dos/timer_dos.h"
#include "host/host.h"

enum {
    IMAGE_W = 320,
    IMAGE_H = 200,
    VIDEO_BIOS = 0x10,
    GRAPHICS_MODE = 0x13,
    DAC_INDEX = 0x3C8, /* ports */
    DAC_DATA = 0x3C9,
    VGA_STATUS = 0x3DA,
    RETRACE = 8,
    LONGEST_WAIT_MS = 20 /* for the display; it shows 70 pictures a second */
};

/* The real-mode vector of DOS's critical errors. _harderr cannot be undone, and DOS/32A warns if it is not. */
static volatile uint32_t *const critical_error_vector = (volatile uint32_t *)(0x24 * 4);
static uint32_t vector_before;

static bool in_graphics;
static uint8_t mode_before;
static uint8_t shown[IMAGE_H][IMAGE_W]; /* what is in video memory, which is slow */
static uint8_t shown_rgb[256][3];

static bool has_vga(void)
{
    union REGS regs;

    memset(&regs, 0, sizeof regs);
    regs.w.ax = 0x1A00; /* which display is there? */
    int386(VIDEO_BIOS, &regs, &regs);
    return regs.h.al == 0x1A && (regs.h.bl == 7 || regs.h.bl == 8);
}

static void set_mode(uint8_t mode)
{
    union REGS regs;

    memset(&regs, 0, sizeof regs);
    regs.h.al = mode;
    int386(VIDEO_BIOS, &regs, &regs);
}

static uint8_t get_mode(void)
{
    union REGS regs;

    memset(&regs, 0, sizeof regs);
    regs.h.ah = 0x0F;
    int386(VIDEO_BIOS, &regs, &regs);
    return regs.h.al & 0x7F;
}

static void write_colors(const uint8_t rgb[256][3])
{
    memcpy(shown_rgb, rgb, sizeof shown_rgb);
    outp(DAC_INDEX, 0);
    for (int i = 0; i < 256; i++) {
        for (int part = 0; part < 3; part++) {
            outp(DAC_DATA, rgb[i][part] >> 2);
        }
    }
}

#pragma off(check_stack) /* called by DOS, on its stack */

/* DOS would ask "Abort, Retry, Fail?", and wait for a key that only the game gets. */
static int __far fail_at_once(unsigned device_error, unsigned error_code, unsigned __far *device)
{
    (void)device_error;
    (void)error_code;
    (void)device;
    return _HARDERR_FAIL;
}

#pragma on(check_stack)

static void on_abort(int signal_number)
{
    (void)signal_number;
    host_shutdown();
}

bool host_init(const char *title, char *error, size_t error_size)
{
    static const uint8_t black[256][3] = {{0}};

    (void)title;
    if (!has_vga()) {
        snprintf(error, error_size, "Super Kof needs a VGA display.");
        return false;
    }
    vector_before = *critical_error_vector;
    _harderr(fail_at_once);
    signal(SIGABRT, on_abort);
    mode_before = get_mode();
    set_mode(GRAPHICS_MODE);
    in_graphics = true;
    memset(shown, 0, sizeof shown); /* as the BIOS leaves video memory */
    write_colors(black);
    timer_dos_start();
    keyboard_dos_start();
    return true;
}

void host_shutdown(void)
{
    keyboard_dos_stop();
    timer_dos_stop();
    if (in_graphics) {
        in_graphics = false;
        set_mode(mode_before);
        *critical_error_vector = vector_before;
    }
}

unsigned host_set_frame_rate(unsigned fps)
{
    (void)fps;
    return 0; /* neither 30 nor 60 divides the display's 70, and presenting 70 times a second is much for a 486 */
}

/* Waits until the display begins a new picture, so that it does not show half of the old one. */
static void wait_for_retrace(void)
{
    uint32_t start = timer_dos_ms();

    while ((inp(VGA_STATUS) & RETRACE) != 0 && timer_dos_ms() - start < LONGEST_WAIT_MS) {
    }
    while ((inp(VGA_STATUS) & RETRACE) == 0 && timer_dos_ms() - start < LONGEST_WAIT_MS) {
    }
}

void host_present(const uint8_t *pixels, const uint8_t rgb[256][3])
{
    uint8_t *video = (uint8_t *)0xA0000;

    wait_for_retrace();
    if (memcmp(shown_rgb, rgb, sizeof shown_rgb) != 0) {
        write_colors(rgb);
    }
    for (int y = 0; y < IMAGE_H; y++) {
        const uint8_t *row = pixels + y * IMAGE_W;
        if (memcmp(shown[y], row, IMAGE_W) != 0) {
            memcpy(shown[y], row, IMAGE_W);
            memcpy(video + y * IMAGE_W, row, IMAGE_W);
        }
    }
}

bool host_poll_event(host_event_t *event)
{
    return keyboard_dos_take(event);
}

uint32_t host_time_ms(void)
{
    return timer_dos_ms();
}

void host_sleep_ms(unsigned ms)
{
    uint32_t start = timer_dos_ms();

    while (timer_dos_ms() - start < ms) {
    }
}

void host_play_sound(const host_tone_t *tones, int count, bool repeat)
{
    timer_dos_play(tones, count, repeat);
}

void host_stop_sound(void)
{
    timer_dos_silence();
}

void host_soften_sound(bool soft)
{
    (void)soft; /* the speaker is on or off, nothing between */
}

const char *host_program_directory(void)
{
    static char path[_MAX_PATH];

    if (_cmdname(path) == NULL) {
        return "";
    }
    char *end = strrchr(path, '\\');
    if (end == NULL) {
        return "";
    }
    end[1] = '\0';
    return path;
}

void host_show_loading(void)
{
    puts("Super Kof is loading...");
    fflush(stdout);
}

void host_show_error(const char *message)
{
    host_shutdown(); /* back to text */
    fprintf(stderr, "superkof: %s\n", message);
}
