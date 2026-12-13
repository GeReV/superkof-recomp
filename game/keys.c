#include "game/keys.h"

#include <string.h>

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
    if (!keys->down[scan_code]) {
        keys->unseen[scan_code] = true;
    }
    keys->release_later[scan_code] = false;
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
        keys->unseen[scan_code] = false;
        keys->release_later[scan_code] = false;
    }
}

void keys_release_after_update(struct keys *keys, uint8_t scan_code)
{
    if (is_scan_code(scan_code) && keys->down[scan_code] && keys->unseen[scan_code]) {
        keys->release_later[scan_code] = true;
    } else {
        keys_release(keys, scan_code);
    }
}

void keys_update_done(struct keys *keys)
{
    for (int i = 1; i <= LAST_SCAN_CODE; i++) {
        if (keys->release_later[i]) {
            keys->down[i] = false;
        }
    }
    memset(keys->unseen, 0, sizeof keys->unseen);
    memset(keys->release_later, 0, sizeof keys->release_later);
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
