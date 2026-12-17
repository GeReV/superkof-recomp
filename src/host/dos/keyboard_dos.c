#include "host/dos/keyboard_dos.h"

#include <conio.h>
#include <dos.h>
#include <string.h>

#include "host/dos/key_decoder.h"

enum {
    KEYBOARD_VECTOR = 9,
    KEYBOARD_DATA = 0x60, /* ports */
    KEYBOARD_CONTROL = 0x61,
    ACKNOWLEDGE = 0x80,
    INTERRUPT_CONTROL = 0x20,
    END_OF_INTERRUPT = 0x20
};

/* clang-format off */
typedef void (__interrupt __far *interrupt_handler_t)(void);
/* clang-format on */

static interrupt_handler_t bios_handler;
static bool started;
static key_decoder_t decoder;

/* As kbd_Int9Handler, EMONKEY 17b1:0000, which does not call the BIOS either. */
static void __interrupt __far on_key(void)
{
    uint8_t byte = (uint8_t)inp(KEYBOARD_DATA);
    int control = inp(KEYBOARD_CONTROL);

    outp(KEYBOARD_CONTROL, control | ACKNOWLEDGE); /* the oldest PCs need this */
    outp(KEYBOARD_CONTROL, control);
    key_decoder_byte(&decoder, byte);
    outp(INTERRUPT_CONTROL, END_OF_INTERRUPT);
}

/* Keys pressed while the game was loading wait in the BIOS's buffer. DOS would take them for a command afterwards. */
static void forget_typed_keys(void)
{
    volatile uint16_t *first = (volatile uint16_t *)0x41A, *end = (volatile uint16_t *)0x41C;

    *first = *end;
}

void keyboard_dos_start(void)
{
    if (started) {
        return;
    }
    started = true;
    memset(&decoder, 0, sizeof decoder);
    bios_handler = _dos_getvect(KEYBOARD_VECTOR);
    _dos_setvect(KEYBOARD_VECTOR, on_key);
    forget_typed_keys();
}

void keyboard_dos_stop(void)
{
    if (!started) {
        return;
    }
    started = false;
    _dos_setvect(KEYBOARD_VECTOR, bios_handler);
}

bool keyboard_dos_take(host_event_t *event)
{
    return key_decoder_take(&decoder, event);
}
