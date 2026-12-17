/* keys.h: which keys are down, and the keys pressed but not yet read. */
#ifndef SUPERKOF_GAME_KEYS_H
#define SUPERKOF_GAME_KEYS_H

#include <stdbool.h>
#include <stdint.h>

enum {
    LAST_SCAN_CODE = 83,
    KEY_RING_SIZE = 16
};

typedef struct keys {
    bool down[LAST_SCAN_CODE + 1]; /* by PC scan code; the game may clear entries itself */
    uint8_t ring[KEY_RING_SIZE];   /* holds one key less than its size */
    uint8_t read, write;
    bool unseen[LAST_SCAN_CODE + 1];        /* went down since the last update */
    bool release_later[LAST_SCAN_CODE + 1]; /* is up again, but the next update shall see it first */
} keys_t;

/* Codes outside 1 to 83 are ignored. The shift and lock keys are not queued. */
void keys_press(keys_t *keys, uint8_t scan_code);
void keys_release(keys_t *keys, uint8_t scan_code);

/* For a key that may have been tapped between two updates: stays down until keys_update_done if no update saw it. */
void keys_release_after_update(keys_t *keys, uint8_t scan_code);

/* An update has seen the keys. */
void keys_update_done(keys_t *keys);

bool keys_pending(const keys_t *keys);
void keys_flush(keys_t *keys);

/* Takes the oldest queued key; 0 when there is none. */
uint8_t keys_take(keys_t *keys);

#endif
