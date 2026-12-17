/* typer: sends key bytes to the program that runs next, at exact times; tests/tools/test_dos.py uses it.
 *
 * Reads KEYS.TXT and stays in memory. There, a number is a wait in ticks of 1/18.2 s, and xHH a byte in hex that the
 * keyboard controller then delivers as if a key had sent it. Unlike DOSBox-X's AUTOTYPE it can hold several keys.
 * A 16-bit program: wcc -ms -s, system dos. */
#include <conio.h>
#include <dos.h>
#include <stdio.h>
#include <stdlib.h>

enum {
    MAX_STEPS = 400,
    TICK_VECTOR = 0x1C,
    IS_BYTE = 0x8000
};

static unsigned steps[MAX_STEPS];
static unsigned count, at, left;
static void(__interrupt __far *next_handler)(void);

static void __interrupt __far on_tick(void)
{
    if (left > 0) {
        left--;
    } else if (at < count && (inp(0x64) & 3) == 0) { /* one byte a tick, when the last one was taken */
        outp(0x64, 0xD2);
        while (inp(0x64) & 2) {
        }
        outp(0x60, steps[at++] & 0xFF);
        if (at < count && !(steps[at] & IS_BYTE)) {
            left = steps[at++];
        }
    }
    _chain_intr(next_handler);
}

int main(void)
{
    char word[16];
    FILE *file = fopen("KEYS.TXT", "r");

    if (file == NULL) {
        return 1;
    }
    while (count < MAX_STEPS && fscanf(file, "%15s", word) == 1) {
        steps[count++] = word[0] == 'x' ? IS_BYTE | (unsigned)strtoul(word + 1, NULL, 16) : atoi(word);
    }
    fclose(file);
    if (count > 0 && !(steps[0] & IS_BYTE)) {
        left = steps[0];
        at = 1;
    }
    next_handler = _dos_getvect(TICK_VECTOR);
    _dos_setvect(TICK_VECTOR, on_tick);
    _dos_keep(0, FP_SEG((void __far *)steps) - _psp + 0x1000); /* the code, and all that data and stack may take */
    return 0;
}
