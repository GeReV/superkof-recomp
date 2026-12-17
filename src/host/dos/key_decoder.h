/* key_decoder.h: from the bytes a PC keyboard sends to key events. Plain C, so that it is tested on any machine. */
#ifndef SUPERKOF_HOST_DOS_KEY_DECODER_H
#define SUPERKOF_HOST_DOS_KEY_DECODER_H

#include <stdbool.h>
#include <stdint.h>

#include "host/host.h"

enum {
    KEY_RING_SIZE = 64,
    KEY_COUNT = 128
};

/* All zero to begin with. */
typedef struct key_decoder {
    bool down[KEY_COUNT]; /* keys whose press was reported, and whose release was not */
    unsigned down_count;
    bool extended;       /* the byte before was E0 */
    unsigned pause_left; /* bytes of the Pause key still to come */

    host_event_t events[KEY_RING_SIZE];
    volatile unsigned taken, added; /* ever; the one is only written by the game, the other by the interrupt */
} key_decoder_t;

/* Takes a byte from the keyboard; called in its interrupt. Repeats are dropped. A press is also dropped if the game has
 * not taken events for so long that the keys' releases might not fit any more. */
void key_decoder_byte(key_decoder_t *k, uint8_t byte);

/* Takes the next event; false when there is none. */
bool key_decoder_take(key_decoder_t *k, host_event_t *event);

#endif
