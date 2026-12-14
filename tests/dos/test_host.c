/* test_host: the DOS host on a real (or emulated) PC. Run by tests/tools/test_dos.py.
 *
 *   test_host            checks the host while it runs, and what it leaves behind
 *   test_host keys       prints the keys that arrive in 6 seconds
 *   test_host save       writes down the state of the PC in STATE.TXT; "check" compares with it
 *   test_host leave HOW  starts the host with a sound and ends by: return, abort, assert, error
 *
 *   test_host screen     prints what is on the text screen: there is no other way to see error messages
 *
 * Prints a line for each check, "ok" or "FAILED" in front. */
#include <assert.h>
#include <conio.h>
#include <dos.h>
#include <i86.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host/host.h"

enum { W = 320, H = 200 };

/* The BIOS's keyboard buffer: offsets of its first key, and behind its last. */
static volatile uint16_t *const typed_first = (volatile uint16_t *)0x41A;
static volatile uint16_t *const typed_end = (volatile uint16_t *)0x41C;

static const struct host_tone long_note = {3000, 0, 1, 20 * HOST_SOUND_CLOCKS};
static uint8_t picture[W * H];
static uint8_t colors[256][3];
static char results[4000]; /* shown at the end: the screen is in graphics mode until then */

static void check(bool ok, const char *what)
{
    size_t length = strlen(results);

    snprintf(results + length, sizeof results - length, "%s %s\n", ok ? "ok" : "FAILED", what);
}

static void check_number(long value, long from, long to, const char *what)
{
    char text[120];

    snprintf(text, sizeof text, "%s: %ld (%ld to %ld)", what, value, from, to);
    check(value >= from && value <= to, text);
}

static uint32_t bios_ticks(void)
{
    return *(volatile uint32_t *)0x46C;
}

static int video_mode(void)
{
    return *(volatile uint8_t *)0x449;
}

/* The largest count of a timer channel that is seen: its interval, nearly. */
static unsigned interval_of(int channel)
{
    unsigned largest = 0;

    for (int i = 0; i < 20000; i++) {
        _disable();
        outp(0x43, channel << 6);
        unsigned count = inp(0x40 + channel);
        count |= (unsigned)inp(0x40 + channel) << 8;
        _enable();
        largest = count > largest ? count : largest;
    }
    return largest;
}

static uint32_t ms_of_bios_ticks(unsigned ticks)
{
    uint32_t tick = bios_ticks();

    while (bios_ticks() == tick) {
    }
    uint32_t ms = host_time_ms();
    while (bios_ticks() - tick <= ticks) {
    }
    return host_time_ms() - ms;
}

/* The BIOS counts what the host tells it, so it cannot show that the host's clock is right. The display can: it has a
 * clock of its own, and begins 70.09 pictures a second. */
static uint32_t ms_of_pictures(int pictures)
{
    uint32_t ms = 0;

    for (int i = 0; i <= pictures; i++) {
        while ((inp(0x3DA) & 8) != 0) {
        }
        while ((inp(0x3DA) & 8) == 0) {
        }
        ms = i == 0 ? host_time_ms() : ms;
    }
    return host_time_ms() - ms;
}

static void test_clock(void)
{
    const struct host_tone sweep = {9000, 1, 2000, 35};

    check_number((long)ms_of_bios_ticks(50), 2735, 2757, "50 ticks in ms");
    check_number((long)ms_of_pictures(140), 1977, 2017, "140 pictures of the display in ms");
    host_play_sound(&sweep, 1, true);
    check_number((long)ms_of_bios_ticks(50), 2735, 2757, "50 ticks in ms during sweeps");
    check_number((long)ms_of_pictures(140), 1977, 2017, "140 pictures in ms during sweeps");
    uint32_t ms = host_time_ms();
    for (int i = 0; i < 400; i++) { /* changes of the timer's speed lose no time */
        host_play_sound(i % 2 == 0 ? &sweep : &long_note, 1, true);
        host_sleep_ms(3);
    }
    uint32_t tick = bios_ticks();
    check_number((long)(host_time_ms() - ms), 1200, 1700, "400 changes of sound in ms");
    check_number((long)ms_of_bios_ticks(20), 1090, 1107, "20 ticks in ms afterwards");
    check(bios_ticks() > tick, "the BIOS counts");
    ms = host_time_ms();
    host_sleep_ms(100);
    check_number((long)(host_time_ms() - ms), 100, 102, "a sleep of 100 ms");
    host_stop_sound();
}

static bool screen_shows(const uint8_t *pixels)
{
    return memcmp((const void *)0xA0000, pixels, W * H) == 0;
}

static void test_picture(void)
{
    uint8_t read_back[256][3];
    bool same = true;

    check_number(video_mode(), 0x13, 0x13, "video mode");
    for (int i = 0; i < W * H; i++) {
        picture[i] = (uint8_t)(i * 7 + i / W);
    }
    for (int i = 0; i < 256; i++) {
        colors[i][0] = (uint8_t)i;
        colors[i][1] = (uint8_t)(255 - i);
        colors[i][2] = (uint8_t)(i * 3);
    }
    host_present(picture, colors);
    check(screen_shows(picture), "the picture is in video memory");
    outp(0x3C7, 0);
    for (int i = 0; i < 768; i++) {
        read_back[i / 3][i % 3] = (uint8_t)inp(0x3C9);
        same = same && read_back[i / 3][i % 3] == colors[i / 3][i % 3] >> 2;
    }
    check(same, "the colours are in the DAC");
    memset(picture + 77 * W, 5, W);
    picture[W * H - 1] ^= 1;
    host_present(picture, colors);
    check(screen_shows(picture), "changed rows reach video memory");
    uint32_t ms = host_time_ms();
    for (int i = 0; i < 35; i++) {
        host_present(picture, colors);
    }
    check_number((long)(host_time_ms() - ms), 480, 520, "35 pictures at 70 Hz in ms");
}

static bool speaker_is_on(void)
{
    return (inp(0x61) & 3) == 3;
}

static void test_speaker(void)
{
    const struct host_tone tones[] = {{3000, 0, 1, HOST_SOUND_CLOCKS / 2}, {0, 0, 1, HOST_SOUND_CLOCKS / 10},
                                      {7000, 0, 1, HOST_SOUND_CLOCKS / 2}};

    check(!speaker_is_on(), "silent at first");
    host_play_sound(tones, 3, false);
    check(speaker_is_on(), "a note sounds at once");
    check_number(interval_of(2), 2900, 3000, "the first note's divisor");
    while (speaker_is_on()) {
    }
    uint32_t ms = host_time_ms();
    while (!speaker_is_on()) {
    }
    check_number((long)(host_time_ms() - ms), 98, 102, "the rest in ms");
    check_number(interval_of(2), 6900, 7000, "the last note's divisor");
    host_sleep_ms(550);
    check(!speaker_is_on(), "silent after the last note");
    host_play_sound(&long_note, 1, true);
    host_stop_sound();
    check(!speaker_is_on(), "silent after a stop");
}

/* Makes the keyboard controller act as if a key had sent this. */
static void send_byte(uint8_t byte)
{
    while (inp(0x64) & 2) {
    }
    outp(0x64, 0xD2);
    while (inp(0x64) & 2) {
    }
    outp(0x60, byte);
    host_sleep_ms(20);
}

static void test_keyboard(void)
{
    struct host_event event;

    check(!host_poll_event(&event), "no key at first");
    send_byte(0x1E);
    send_byte(0x9E);
    check(host_poll_event(&event) && event.type == HOST_EVENT_KEY_DOWN && event.scan_code == 0x1E, "a key goes down");
    check(host_poll_event(&event) && event.type == HOST_EVENT_KEY_UP && event.scan_code == 0x1E, "and up");
    check(!host_poll_event(&event), "and no more");
}

static void test_bad_disk(void)
{
    uint32_t ms = host_time_ms();
    FILE *file = fopen("A:\\SCORE.DAT", "wb"); /* DOS would ask "Abort, Retry, Fail?" */

    check(file == NULL, "no file on a missing disk");
    check_number((long)(host_time_ms() - ms), 0, 5000, "ms to find that out");
}

static int test_all(void)
{
    char error[200] = "";
    uint32_t vector8 = *(volatile uint32_t *)0x20, vector9 = *(volatile uint32_t *)0x24;

    host_shutdown(); /* before anything was started */
    _disable();
    *typed_first = 0x1E; /* one key was typed while the game was loading */
    *typed_end = 0x20;
    _enable();
    check(host_init("test", error, sizeof error), "starts");
    check(host_set_frame_rate(30) == 0, "the game keeps the pace");
    test_clock();
    test_picture();
    test_speaker();
    test_keyboard();
    test_bad_disk();
    host_play_sound(&long_note, 1, true);
    host_shutdown();
    host_shutdown();
    check(!speaker_is_on(), "silent at the end");
    check(*typed_first == *typed_end, "DOS gets no key typed before the game");
    check_number(interval_of(0), 65000, 65535, "the timer's interval at the end");
    check_number(video_mode(), 3, 3, "video mode at the end");
    check(vector8 == *(volatile uint32_t *)0x20 && vector9 == *(volatile uint32_t *)0x24, "the vectors are back");
    check(strchr(host_program_directory(), ':') != NULL &&
              host_program_directory()[strlen(host_program_directory()) - 1] == '\\', host_program_directory());
    check(host_init("test", error, sizeof error), "starts again");
    host_shutdown();
    printf("%s", results);
    return 0;
}

static int print_keys(void)
{
    struct host_event event;
    char error[200];

    if (!host_init("test", error, sizeof error)) {
        return 1;
    }
    for (uint32_t ms = host_time_ms(); host_time_ms() - ms < 6000;) {
        if (host_poll_event(&event)) {
            size_t length = strlen(results);
            snprintf(results + length, sizeof results - length, "%s%d ", event.type == HOST_EVENT_KEY_UP ? "-" : "+",
                     event.scan_code);
        }
    }
    host_shutdown();
    printf("%s\n", results);
    return 0;
}

static int save_or_check(bool save)
{
    uint32_t now[3], before[3] = {0, 0, 0};
    FILE *file = fopen("STATE.TXT", save ? "wb" : "rb");

    memcpy(now, (const void *)0x20, 8); /* the vectors of interrupts 8 and 9 */
    memcpy(&now[2], (const void *)0x90, 4); /* and of critical errors */
    if (file == NULL) {
        return 1;
    }
    if (save) {
        fwrite(now, sizeof now, 1, file);
    } else {
        check(fread(before, sizeof before, 1, file) == 1 && memcmp(now, before, sizeof now) == 0, "vectors");
        check_number(interval_of(0), 65000, 65535, "timer");
        check_number(video_mode(), 3, 3, "video mode");
        check(!speaker_is_on(), "silent");
        printf("%s", results);
    }
    fclose(file);
    return 0;
}

static int print_screen(void)
{
    const char *screen = (const char *)0xB8000;

    for (int y = 0; y < 25; y++) {
        for (int x = 0; x < 80; x++) {
            putchar(screen[(y * 80 + x) * 2]);
        }
        putchar('\n');
    }
    return 0;
}

static int leave(const char *how)
{
    char error[200];

    if (!host_init("test", error, sizeof error)) {
        return 1;
    }
    atexit(host_shutdown);
    host_play_sound(&long_note, 1, true);
    host_sleep_ms(50);
    if (strcmp(how, "abort") == 0) {
        abort();
    }
    assert(strcmp(how, "assert") != 0);
    if (strcmp(how, "error") == 0) {
        host_show_error("something went wrong");
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "leave") == 0) {
        return leave(argv[2]);
    }
    if (argc == 2 && strcmp(argv[1], "keys") == 0) {
        return print_keys();
    }
    if (argc == 2 && strcmp(argv[1], "screen") == 0) {
        return print_screen();
    }
    if (argc == 2) {
        return save_or_check(strcmp(argv[1], "save") == 0);
    }
    return test_all();
}
