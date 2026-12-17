/* types.h: the game's kinds, items and small records. Numbers are the original's: traces and tables use them. */
#ifndef SUPERKOF_GAME_TYPES_H
#define SUPERKOF_GAME_TYPES_H

#include <stdbool.h>
#include <stdint.h>

typedef enum object_kind {
    KIND_DOOR = 0,
    KIND_ITEM = 1,
    KIND_PLAYER = 2,
    KIND_DYING = 4,
    KIND_PLAYER_DEAD = 5,
    KIND_BOUNCE_BLOCK = 6,
    KIND_HOMING_MISSILE = 7,
    KIND_SLOW_WALKER = 8,
    KIND_CHASE_HOPPER = 9,
    KIND_PING_PONG_FIXTURE = 10,
    KIND_GROWING_FIXTURE = 11,
    KIND_BOUNCING_BALL = 12,
    KIND_HOPPER = 13,
    KIND_BOMBER = 14,
    KIND_BOMB = 15,
    KIND_FAST_WALKER = 16,
    KIND_PATROLLER = 17,
    KIND_CEILING_DROPPER = 18,
    KIND_HOMING_FLYER = 19,
    KIND_BOUNCING_BLOB = 20,
    KIND_BOSS_L8 = 21,
    KIND_BOSS_L8_SEGMENT = 22,
    KIND_BOSS_L12 = 23,
    KIND_BOSS_L12_RIDER = 24,
    KIND_FUSE = 25,
    KIND_BOSS_L20 = 26,
    KIND_BOSS_L16 = 27,
    KIND_BOUNCING_FLYER = 28,
    KIND_COUNT = 29
} object_kind_t;

/* An item is also its frame in the item sprite. */
typedef enum item {
    ITEM_RING = 1,
    ITEM_FIREBALL = 2,
    ITEM_BOOTS = 3,
    ITEM_POTION = 4,
    ITEM_SCROLL = 5,
    ITEM_KEY = 6,
    ITEM_MONKEY = 7,
    ITEM_MONEY_BAG = 8,
    ITEM_DIAMOND = 9,
    ITEM_RUBY = 10,
    ITEM_CHEST = 11
} item_t;

/* Places in the panel's item box: row * 3 + column. */
typedef enum item_slot {
    SLOT_FIREBALL,
    SLOT_BOOTS,
    SLOT_SCROLL,
    SLOT_RING,
    SLOT_KEY,
    SLOT_MONKEY,
    ITEM_SLOT_COUNT
} item_slot_t;

/* Door ids with a meaning of their own. All but the first two also index the warp table. */
typedef enum door {
    DOOR_HIGH_SCORES = 3,
    DOOR_QUIT = 4,
    DOOR_NEEDS_KEY = 16,
    DOOR_NEEDS_MONKEY = 18
} door_t;

typedef enum sound_effect {
    SOUND_SHOT,
    SOUND_LAND,
    SOUND_HIT,
    SOUND_STOMP,
    SOUND_DYING,
    SOUND_LOCKED,
    SOUND_EXTRA_LIFE
} sound_effect_t;

/* What a block does to whoever touches it. 1, 4 and 5 are also the tile attributes in the manifest. */
typedef enum collision_class {
    CLASS_NONE = 0,
    CLASS_SOLID = 1,
    CLASS_ENEMY = 2,
    CLASS_PLAYER = 3,
    CLASS_PLATFORM = 4, /* solid from above only */
    CLASS_DEADLY = 5,
    CLASS_DOOR = 6,
    CLASS_ITEM = 7
} collision_class_t;

/* Scan codes the game looks at. */
typedef enum scan_code {
    SCAN_Q = 16,
    SCAN_P = 25,
    SCAN_ENTER = 28,
    SCAN_CTRL = 29,
    SCAN_S = 31,
    SCAN_M = 50,
    SCAN_SPACE = 57,
    SCAN_F1 = 59,
    SCAN_F6 = 64,
    SCAN_F8 = 66,
    SCAN_F9 = 67,
    SCAN_UP = 72,
    SCAN_LEFT = 75,
    SCAN_PAD5 = 76,
    SCAN_RIGHT = 77,
    SCAN_DOWN = 80
} scan_code_t;

/* x counts 8-pixel columns from the level's left edge, y pixels from the playfield's top. */
typedef struct object {
    int16_t x, y;
    uint8_t aux; /* per kind: a timer, a phase, a door id or an item's presence flag */
    uint8_t hp, ground_block, sprite, frame;
    int8_t saved_dx, saved_dy, dx, dy;
    int16_t base_y;
    int8_t kind;
    bool persistent; /* stays when it is far outside the window */
    uint8_t coll_class, ground_class;
    uint32_t id; /* for smooth motion only: a slot number changes hands, this does not */
} object_t;

typedef struct shot {
    int16_t x, y;
    uint8_t image;
    int8_t dy, dx;
    uint32_t id; /* as for objects */
} shot_t;

typedef struct parallax_layer {
    int16_t x, y, base_x;
    uint8_t sprite;
} parallax_layer_t;

/* A rectangle that stops or hurts. All four edges are inside it. */
typedef struct block {
    int16_t left, top, right, bottom;
    uint8_t coll_class;
} block_t;

typedef struct trail_step {
    int16_t x, y;
    uint8_t frame;
} trail_step_t;

#endif
