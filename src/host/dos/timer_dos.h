/* timer_dos.h: the PC's timer interrupt. It keeps the time and plays the sound. */
#ifndef SUPERKOF_HOST_DOS_TIMER_DOS_H
#define SUPERKOF_HOST_DOS_TIMER_DOS_H

#include <stdbool.h>
#include <stdint.h>

#include "host/host.h"

void timer_dos_start(void);

/* Silences the speaker and gives the timer back to the BIOS. Does nothing if it was not started. */
void timer_dos_stop(void);

uint32_t timer_dos_ms(void);
void timer_dos_play(const struct host_tone *tones, int count, bool repeat);
void timer_dos_silence(void);

#endif
