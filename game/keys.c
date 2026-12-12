#include "game/keys.h"

static bool is_scan_code(uint8_t scan_code)
{
    return scan_code >= 1 && scan_code <= LAST_SCAN_CODE;
}

/* Ctrl, the Shifts, Alt and the lock keys. */
static bool is_queued(uint8_t scan_code)
{
    switch (scan_code) {
    case 29:
    case 42:
    case 54:
    case 56:
    case 58:
    case 69:
    case 70:
        return false;
    default:
        return true;
    }
}

static uint8_t next_place(uint8_t place)
{
    return (uint8_t)((place + 1) % KEY_RING_SIZE);
}

void keys_press(struct keys *keys, uint8_t scan_code)
{
    if (!is_scan_code(scan_code)) {
        return;
    }
    keys->down[scan_code] = true;
    if (!is_queued(scan_code)) {
        return;
    }
    keys->ring[keys->write] = scan_code;
    keys->write = next_place(keys->write);
    if (keys->write == keys->read) {
        keys->read = next_place(keys->read); /* full: the oldest key is lost */
    }
}

void keys_release(struct keys *keys, uint8_t scan_code)
{
    if (is_scan_code(scan_code)) {
        keys->down[scan_code] = false;
    }
}

bool keys_pending(const struct keys *keys)
{
    return keys->read != keys->write;
}

void keys_flush(struct keys *keys)
{
    keys->write = keys->read;
}

uint8_t keys_take(struct keys *keys)
{
    if (!keys_pending(keys)) {
        return 0;
    }
    uint8_t scan_code = keys->ring[keys->read];
    keys->read = next_place(keys->read);
    return scan_code;
}
