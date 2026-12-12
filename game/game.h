/* game.h: the whole state of the game. */
#ifndef SUPERKOF_GAME_GAME_H
#define SUPERKOF_GAME_GAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "game/keys.h"
#include "game/types.h"
#include "render/render.h"

enum {
    FOLLOWER = 0, /* objects[0] */
    PLAYER = 1,   /* objects[1] */
    OBJECT_SLOTS = 16,
    SPAWN_LIMIT = 15, /* nothing spawns in play once this many objects exist */
    MAX_SHOTS = 5,
    MAX_PARALLAX_LAYERS = 5,
    MAX_BLOCKS = 40,
    PRESENT_FLAGS = 85,
    SOUND_QUEUE_SIZE = 4,
    FULL_ENERGY = 10,
    MAX_LIVES = 6
};

/* How the player came into the room, or left it. */
enum entry_mode { ENTER_FROM_RIGHT, ENTER_FROM_LEFT, ENTER_AT_POSITION, ENTER_AFTER_DEATH };

struct game {
    const struct assets *assets;
    struct renderer renderer;
    struct keys keys;
    uint32_t random_seed;

    /* the level */
    uint8_t level; /* 1 to 20 */
    const struct tile_set *tile_set;
    struct level_map map; /* a copy: the level 8 boss changes it */
    uint8_t spawn_rate;
    struct parallax_layer parallax[MAX_PARALLAX_LAYERS];
    uint8_t parallax_count;
    bool present[PRESENT_FLAGS + 1]; /* by flag number from 1: bosses 1 to 4, then items not yet taken */

    /* Objects keep the original's numbers. Slots past object_count keep their old values, and a new object inherits
     * what its spawning does not set. */
    struct object objects[OBJECT_SLOTS];
    uint8_t object_count; /* the follower is not counted: the last object is objects[object_count] */
    struct shot shots[MAX_SHOTS];
    uint8_t shot_count;
    struct block blocks[MAX_BLOCKS + 1]; /* from 1: in the player's turn, block n is object n + 1 */
    uint8_t block_count;

    /* the player */
    uint16_t entry_x, entry_y;
    uint8_t entry_frame, entry_mode;
    uint8_t lives;
    int32_t score, next_life_score;
    uint8_t invincible_timer, super_jump_timer;
    bool item_flags[ITEM_SLOT_COUNT];
    bool follower_on;
    struct trail_step trail[2];
    uint8_t trail_slot; /* 1 or 2 */
    int16_t companion_x, companion_y;

    /* the room being played */
    int16_t scroll_x;
    uint16_t frame_counter;
    uint8_t end_countdown;
    uint8_t last_key;
    bool help_request, score_changed, scroll_in_next;
    uint8_t sound_queue[SOUND_QUEUE_SIZE];
    uint8_t sound_queue_count;
};

/* Frame numbers start at 1. A number the sprite lacks gives an empty frame, which draws nothing. */
const struct sprite_frame *game_sprite_frame(const struct game *g, int sprite, int frame);

/* The frame an object shows now. */
const struct sprite_frame *game_object_frame(const struct game *g, const struct object *object);

/* Refuses art whose frame or tile counts differ from the original's, because animations time parts of the game. */
bool game_check_assets(const struct assets *assets, char *error, size_t error_size);

#endif
