#include "host/dos/key_decoder.h"

enum {
    RELEASED = 0x80, /* added to the key's code */
    EXTENDED = 0xE0, /* before the codes of keys that the first PC did not have, or had only once */
    PAUSE = 0xE1,    /* before the five other bytes of Pause, which has no release */
    LEFT_SHIFT = 0x2A,
    RIGHT_SHIFT = 0x36
};

static void add_event(struct key_decoder *k, enum host_event_type type, uint8_t key)
{
    struct host_event *event = &k->events[k->added % KEY_RING_SIZE];

    event->type = type;
    event->scan_code = key;
    k->added++; /* last: the event is complete */
}

static void press(struct key_decoder *k, uint8_t key)
{
    unsigned room = KEY_RING_SIZE - (k->added - k->taken);

    if (k->down[key] || room < k->down_count + 2) { /* this press, its release and all the others' */
        return;
    }
    k->down[key] = true;
    k->down_count++;
    add_event(k, HOST_EVENT_KEY_DOWN, key);
}

static void release(struct key_decoder *k, uint8_t key)
{
    if (!k->down[key]) {
        return;
    }
    k->down[key] = false;
    k->down_count--;
    add_event(k, HOST_EVENT_KEY_UP, key);
}

void key_decoder_byte(struct key_decoder *k, uint8_t byte)
{
    uint8_t key = (uint8_t)(byte & ~RELEASED);
    bool extended = k->extended;

    if (k->pause_left > 0) {
        k->pause_left--;
        return;
    }
    if (byte == PAUSE) {
        k->pause_left = 5;
        return;
    }
    k->extended = byte == EXTENDED;
    /* With Num Lock or Shift, the keyboard puts shifts of its own around the arrow keys. */
    if (k->extended || key == 0 || (extended && (key == LEFT_SHIFT || key == RIGHT_SHIFT))) {
        return;
    }
    if (byte & RELEASED) {
        release(k, key); /* not reported as down: an answer to the PC, or a key held since before the game */
    } else {
        press(k, key);
    }
}

bool key_decoder_take(struct key_decoder *k, struct host_event *event)
{
    if (k->taken == k->added) {
        return false;
    }
    *event = k->events[k->taken % KEY_RING_SIZE];
    k->taken++; /* last: the place may be used again */
    return true;
}
