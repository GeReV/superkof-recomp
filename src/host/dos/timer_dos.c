#include "host/dos/timer_dos.h"

#include <conio.h>
#include <dos.h>
#include <i86.h>

#include "host/dos/tone_player.h"

enum {
    TIMER_VECTOR = 8,
    INTERRUPT_CONTROL = 0x20, /* port of the interrupt controller */
    END_OF_INTERRUPT = 0x20,
    READ_REQUESTS = 0x0A, /* the next read tells which interrupts wait */

    CLOCK_DATA = 0x40, /* ports of the timer chip */
    SPEAKER_DATA = 0x42,
    TIMER_CONTROL = 0x43,
    CLOCK_LATCH = 0x00,   /* keep the count for reading */
    CLOCK_MODE = 0x34,    /* count down by one, over and over */
    BIOS_MODE = 0x36,     /* what the BIOS sets */
    SPEAKER_MODE = 0xB6,  /* a square wave */

    SPEAKER_GATE = 0x61, /* port */
    GATE_BITS = 3,

    BIOS_INTERVAL = 65536,  /* clocks */
    SLOW_INTERVAL = 1193,   /* 1000 interrupts a second */
    SWEEP_INTERVAL = 298    /* 4000: enough for sweeps to sound right */
};

/* clang-format off */
typedef void (__interrupt __far *interrupt_handler_t)(void);
/* clang-format on */

static interrupt_handler_t bios_handler;
static bool started;

/* All of this belongs to the interrupt; others touch it only with interrupts off. */
static tone_player_t player;
static uint32_t interval;    /* clocks between interrupts */
static uint32_t odd_clocks;  /* passed, but not at an interrupt */
static uint32_t ms_part;     /* 1000 times the clocks of the running millisecond */
static uint32_t bios_clocks; /* since the BIOS last had its interrupt */
static volatile uint32_t ms_count;

static void write_speaker(tone_output_t output)
{
    if (!output.changed) {
        return;
    }
    if (!output.gate) {
        outp(SPEAKER_GATE, inp(SPEAKER_GATE) & ~GATE_BITS);
        return;
    }
    if (output.restart) {
        outp(TIMER_CONTROL, SPEAKER_MODE);
    }
    outp(SPEAKER_DATA, output.divisor & 0xFF);
    outp(SPEAKER_DATA, output.divisor >> 8);
    if (output.restart) {
        outp(SPEAKER_GATE, inp(SPEAKER_GATE) | GATE_BITS);
    }
}

/* Starts a new interval now, without losing the part of the old one that is over. Interrupts are off. */
static void set_interval(uint32_t clocks)
{
    if (interval == clocks) {
        return;
    }
    outp(TIMER_CONTROL, CLOCK_LATCH);
    uint32_t left = inp(CLOCK_DATA);
    left |= (uint32_t)inp(CLOCK_DATA) << 8;
    odd_clocks += left < interval ? interval - left : 0;
    outp(INTERRUPT_CONTROL, READ_REQUESTS);
    if (inp(INTERRUPT_CONTROL) & 1) {
        odd_clocks += interval - clocks; /* one is waiting, and will count as a new one; may wrap around, and back */
    }
    interval = clocks;
    outp(TIMER_CONTROL, CLOCK_MODE);
    outp(CLOCK_DATA, (int)(clocks & 0xFF));
    outp(CLOCK_DATA, (int)(clocks >> 8));
}

static void __interrupt __far on_timer(void)
{
    uint32_t clocks = interval + odd_clocks;

    odd_clocks = 0;
    ms_part += clocks * 1000;
    while (ms_part >= HOST_SOUND_CLOCKS) {
        ms_part -= HOST_SOUND_CLOCKS;
        ms_count++;
    }
    write_speaker(tone_player_advance(&player, clocks));
    if (player.count == 0) {
        set_interval(SLOW_INTERVAL);
    }

    bios_clocks += clocks;
    if (bios_clocks >= BIOS_INTERVAL) {
        bios_clocks -= BIOS_INTERVAL;
        bios_handler(); /* it also ends the interrupt */
    } else {
        outp(INTERRUPT_CONTROL, END_OF_INTERRUPT);
    }
}

void timer_dos_start(void)
{
    if (started) {
        return;
    }
    started = true;
    bios_handler = _dos_getvect(TIMER_VECTOR);
    _disable();
    tone_player_stop(&player);
    write_speaker(tone_player_advance(&player, 0));
    interval = 0;
    odd_clocks = 0;
    _dos_setvect(TIMER_VECTOR, on_timer);
    _disable(); /* DOS may have turned them on */
    set_interval(SLOW_INTERVAL);
    odd_clocks = 0;
    _enable();
}

void timer_dos_stop(void)
{
    if (!started) {
        return;
    }
    started = false;
    timer_dos_silence();
    _dos_setvect(TIMER_VECTOR, bios_handler);
    _disable();
    outp(TIMER_CONTROL, BIOS_MODE);
    outp(CLOCK_DATA, 0);
    outp(CLOCK_DATA, 0);
    _enable();
}

uint32_t timer_dos_ms(void)
{
    return ms_count;
}

void timer_dos_play(const host_tone_t *tones, int count, bool repeat)
{
    _disable();
    tone_player_play(&player, tones, count, repeat);
    set_interval(tone_player_has_sweep(&player) ? SWEEP_INTERVAL : SLOW_INTERVAL);
    write_speaker(tone_player_advance(&player, 0));
    _enable();
}

void timer_dos_silence(void)
{
    _disable();
    tone_player_stop(&player);
    write_speaker(tone_player_advance(&player, 0));
    _enable();
}
