#include "game/level_data.h"

/* clang-format off */
const uint8_t level_tile_set[LEVEL_COUNT] = {3, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4, 5, 5, 5, 5};

const uint8_t level_spawn_rate[LEVEL_COUNT] = {NO_SPAWNS, 30, 19, 18,        17, 16, 15, NO_SPAWNS, 15, 15,
                                               14,        NO_SPAWNS, 14, 14, 14, NO_SPAWNS, 14, 14, 14, NO_SPAWNS};

/* Columns: level, flag, x, y, frame, sprite, kind, hp, aux, base_y. Every item's kind has sprite 16. */
const placement_t placements[PLACEMENT_COUNT] = {
    /* level 1 */
    {1, 0, 64, 106, 1, 17, KIND_DOOR, 0, 1, 0},
    {1, 0, 78, 106, 1, 17, KIND_DOOR, 0, DOOR_HIGH_SCORES, 0},
    {1, 0, 94, 106, 1, 17, KIND_DOOR, 0, DOOR_QUIT, 0},
    /* level 2 */
    {2, 0, 10, 106, 1, 17, KIND_DOOR, 0, 5, 0},
    {2, 5, 20, 128, ITEM_FIREBALL, 16, KIND_ITEM, 1, 5, 0},
    {2, 6, 57, 61, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 6, 0},
    /* level 3 */
    {3, 7, 73, 29, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 7, 0},
    {3, 8, 131, 100, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 8, 0},
    {3, 9, 215, 60, ITEM_DIAMOND, 16, KIND_ITEM, 1, 9, 0},
    {3, 10, 267, 100, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 10, 0},
    /* level 4 */
    {4, 0, 30, 80, 1, 6, KIND_PING_PONG_FIXTURE, 0, 0, 0},
    {4, 0, 132, 96, 1, 6, KIND_PING_PONG_FIXTURE, 0, 0, 0},
    {4, 0, 133, 96, 1, 6, KIND_PING_PONG_FIXTURE, 0, 0, 0},
    {4, 0, 134, 96, 1, 6, KIND_PING_PONG_FIXTURE, 0, 0, 0},
    {4, 11, 21, 125, ITEM_SCROLL, 16, KIND_ITEM, 1, 11, 0},
    {4, 12, 47, 125, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 12, 0},
    {4, 13, 109, 109, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 13, 0},
    {4, 14, 123, 125, ITEM_RING, 16, KIND_ITEM, 1, 14, 0},
    {4, 15, 181, 125, ITEM_DIAMOND, 16, KIND_ITEM, 1, 15, 0},
    {4, 16, 255, 125, ITEM_POTION, 16, KIND_ITEM, 1, 16, 0},
    {4, 17, 297, 13, ITEM_DIAMOND, 16, KIND_ITEM, 1, 17, 0},
    /* level 5 */
    {5, 0, 200, 80, 1, 13, KIND_GROWING_FIXTURE, 0, 0, 144},
    {5, 0, 205, 80, 1, 13, KIND_GROWING_FIXTURE, 0, 0, 144},
    {5, 0, 210, 80, 1, 13, KIND_GROWING_FIXTURE, 0, 0, 144},
    {5, 18, 49, 54, ITEM_DIAMOND, 16, KIND_ITEM, 1, 18, 0},
    {5, 19, 87, 22, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 19, 0},
    {5, 20, 167, 70, ITEM_DIAMOND, 16, KIND_ITEM, 1, 20, 0},
    {5, 21, 202, 124, ITEM_RUBY, 16, KIND_ITEM, 1, 21, 0},
    {5, 22, 141, 38, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 22, 0},
    /* level 6 */
    {6, 0, 115, 80, 1, 13, KIND_GROWING_FIXTURE, 0, 0, 144},
    {6, 23, 25, 40, ITEM_DIAMOND, 16, KIND_ITEM, 1, 23, 0},
    {6, 24, 55, 38, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 24, 0},
    {6, 25, 171, 12, ITEM_SCROLL, 16, KIND_ITEM, 1, 25, 0},
    {6, 26, 211, 12, ITEM_POTION, 16, KIND_ITEM, 1, 26, 0},
    {6, 27, 285, 60, ITEM_RUBY, 16, KIND_ITEM, 1, 27, 0},
    {6, 28, 305, 30, ITEM_DIAMOND, 16, KIND_ITEM, 1, 28, 0},
    /* level 7 */
    {7, 29, 27, 77, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 29, 0},
    {7, 30, 71, 125, ITEM_RUBY, 16, KIND_ITEM, 1, 30, 0},
    {7, 31, 127, 77, ITEM_RING, 16, KIND_ITEM, 1, 31, 0},
    {7, 32, 179, 125, ITEM_DIAMOND, 16, KIND_ITEM, 1, 32, 0},
    {7, 33, 255, 61, ITEM_SCROLL, 16, KIND_ITEM, 1, 33, 0},
    {7, 34, 300, 13, ITEM_DIAMOND, 16, KIND_ITEM, 1, 34, 0},
    /* level 8 */
    {8, 1, 30, 100, 1, 22, KIND_BOSS_L8, 10, 0, 0},
    {8, 1, 30, 100, 1, 23, KIND_BOSS_L8_SEGMENT, 0, 0, 0},
    {8, 1, 30, 100, 1, 23, KIND_BOSS_L8_SEGMENT, 0, 0, 0},
    {8, 1, 30, 100, 1, 23, KIND_BOSS_L8_SEGMENT, 0, 0, 0},
    {8, 1, 30, 100, 1, 23, KIND_BOSS_L8_SEGMENT, 0, 0, 0},
    /* level 9 */
    {9, 35, 27, 101, ITEM_RUBY, 16, KIND_ITEM, 1, 35, 0},
    {9, 36, 61, 61, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 36, 0},
    {9, 37, 85, 125, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 37, 0},
    {9, 38, 147, 77, ITEM_DIAMOND, 16, KIND_ITEM, 1, 38, 0},
    {9, 39, 223, 45, ITEM_RUBY, 16, KIND_ITEM, 1, 39, 0},
    /* level 10 */
    {10, 0, 85, 80, 1, 15, KIND_PATROLLER, 0, 0, 0},
    {10, 40, 21, 29, ITEM_DIAMOND, 16, KIND_ITEM, 1, 40, 0},
    {10, 41, 103, 45, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 41, 0},
    {10, 42, 111, 45, ITEM_SCROLL, 16, KIND_ITEM, 1, 42, 0},
    {10, 43, 131, 45, ITEM_POTION, 16, KIND_ITEM, 1, 43, 0},
    {10, 44, 147, 45, ITEM_RUBY, 16, KIND_ITEM, 1, 44, 0},
    {10, 45, 189, 125, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 45, 0},
    {10, 46, 187, 125, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 46, 0},
    /* level 11 */
    {11, 47, 33, 93, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 47, 0},
    {11, 48, 19, 29, ITEM_RUBY, 16, KIND_ITEM, 1, 48, 0},
    {11, 49, 75, 13, ITEM_DIAMOND, 16, KIND_ITEM, 1, 49, 0},
    {11, 50, 105, 125, ITEM_RUBY, 16, KIND_ITEM, 1, 50, 0},
    {11, 51, 219, 45, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 51, 0},
    {11, 52, 263, 93, ITEM_DIAMOND, 16, KIND_ITEM, 1, 52, 0},
    {11, 0, 75, 16, 1, 21, KIND_BOUNCING_BLOB, 3, 0, 0},
    /* level 12 */
    {12, 2, 30, 85, 1, 24, KIND_BOSS_L12, 15, 0, 0},
    {12, 2, 30, 100, 1, 25, KIND_BOSS_L12_RIDER, 0, 0, 0},
    {12, 0, 40, 106, 1, 17, KIND_DOOR, 0, 8, 0},
    /* level 13 */
    {13, 0, 56, 16, 1, 18, KIND_CEILING_DROPPER, 3, 0, 0},
    {13, 0, 60, 16, 1, 18, KIND_CEILING_DROPPER, 3, 0, 0},
    {13, 0, 64, 16, 1, 18, KIND_CEILING_DROPPER, 3, 0, 0},
    {13, 0, 78, 16, 1, 21, KIND_BOUNCING_BLOB, 3, 0, 0},
    {13, 0, 60, 90, 1, 40, KIND_DOOR, 0, 11, 0},
    {13, 53, 100, 77, ITEM_POTION, 16, KIND_ITEM, 1, 53, 0},
    {13, 54, 178, 93, ITEM_RUBY, 16, KIND_ITEM, 1, 54, 0},
    {13, 55, 308, 125, ITEM_DIAMOND, 16, KIND_ITEM, 1, 55, 0},
    {13, 56, 386, 109, ITEM_KEY, 16, KIND_ITEM, 1, 56, 0},
    {13, 57, 11, 90, ITEM_RING, 16, KIND_ITEM, 1, 57, 0},
    /* level 14 */
    {14, 0, 25, 106, 1, 40, KIND_DOOR, 0, 9, 0},
    {14, 0, 287, 106, 1, 40, KIND_DOOR, 0, 10, 0},
    {14, 58, 65, 45, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 58, 0},
    {14, 59, 113, 128, ITEM_RUBY, 16, KIND_ITEM, 1, 59, 0},
    {14, 60, 205, 77, ITEM_SCROLL, 16, KIND_ITEM, 1, 60, 0},
    {14, 61, 255, 77, ITEM_DIAMOND, 16, KIND_ITEM, 1, 61, 0},
    {14, 62, 307, 125, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 62, 0},
    {14, 63, 377, 29, ITEM_RUBY, 16, KIND_ITEM, 1, 63, 0},
    /* level 15 */
    {15, 64, 41, 25, ITEM_RUBY, 16, KIND_ITEM, 1, 64, 0},
    {15, 65, 125, 0, ITEM_BOOTS, 16, KIND_ITEM, 1, 65, 0},
    {15, 66, 208, 59, ITEM_DIAMOND, 16, KIND_ITEM, 1, 66, 0},
    {15, 67, 256, 107, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 67, 0},
    /* level 16 */
    {16, 3, 22, 84, 1, 27, KIND_BOSS_L16, 20, 0, 0},
    {16, 0, 24, 112, 1, 8, KIND_BOUNCE_BLOCK, 0, 0, 0},
    {16, 0, 25, 102, 1, 8, KIND_BOUNCE_BLOCK, 0, 0, 0},
    {16, 0, 26, 112, 1, 8, KIND_BOUNCE_BLOCK, 0, 0, 0},
    {16, 0, 47, 106, 1, 40, KIND_DOOR, 0, 6, 0},
    /* level 17 */
    {17, 0, 10, 106, 1, 17, KIND_DOOR, 0, 7, 0},
    {17, 0, 77, 106, 1, 17, KIND_DOOR, 0, 12, 0},
    {17, 0, 133, 106, 1, 17, KIND_DOOR, 0, 14, 0},
    {17, 68, 39, 107, ITEM_RUBY, 16, KIND_ITEM, 1, 68, 0},
    {17, 69, 101, 107, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 69, 0},
    {17, 70, 123, 43, ITEM_RUBY, 16, KIND_ITEM, 1, 70, 0},
    {17, 71, 175, 110, ITEM_CHEST, 16, KIND_ITEM, 1, 71, 0},
    {17, 72, 235, 27, ITEM_SCROLL, 16, KIND_ITEM, 1, 72, 0},
    /* level 18 */
    {18, 0, 153, 122, 1, 17, KIND_DOOR, 0, 15, 0},
    {18, 0, 303, 122, 1, 17, KIND_DOOR, 0, DOOR_NEEDS_KEY, 0},
    {18, 0, 303, 42, 1, 17, KIND_DOOR, 0, DOOR_NEEDS_MONKEY, 0},
    {18, 73, 37, 75, ITEM_RUBY, 16, KIND_ITEM, 1, 73, 0},
    {18, 74, 79, 59, ITEM_RING, 16, KIND_ITEM, 1, 74, 0},
    {18, 75, 173, 27, ITEM_POTION, 16, KIND_ITEM, 1, 75, 0},
    {18, 76, 243, 126, ITEM_CHEST, 16, KIND_ITEM, 1, 76, 0},
    {18, 77, 255, 126, ITEM_CHEST, 16, KIND_ITEM, 1, 77, 0},
    {18, 78, 261, 126, ITEM_CHEST, 16, KIND_ITEM, 1, 78, 0},
    /* level 19 */
    {19, 0, 9, 122, 1, 17, KIND_DOOR, 0, 13, 0},
    {19, 0, 61, 58, 1, 17, KIND_DOOR, 0, 17, 0},
    {19, 79, 7, 30, ITEM_BOOTS, 16, KIND_ITEM, 1, 79, 0},
    {19, 80, 17, 126, ITEM_CHEST, 16, KIND_ITEM, 1, 80, 0},
    {19, 81, 61, 128, ITEM_MONKEY, 16, KIND_ITEM, 1, 81, 0},
    {19, 82, 85, 80, ITEM_RUBY, 16, KIND_ITEM, 1, 82, 0},
    {19, 83, 107, 27, ITEM_DIAMOND, 16, KIND_ITEM, 1, 83, 0},
    {19, 84, 113, 128, ITEM_MONEY_BAG, 16, KIND_ITEM, 1, 84, 0},
    /* level 20 */
    {20, 4, 65, 83, 1, 26, KIND_BOSS_L20, 25, 0, 0},
    {20, 4, 15, 122, 1, 17, KIND_DOOR, 0, 19, 0},
};

const warp_t warps[WARP_COUNT + 1] = {
    {0, 0, 0}, /* there is no door 0 */
    {2, 10, 108}, {2, 10, 108}, {2, 10, 108}, {2, 10, 108}, {1, 44, 108},
    {17, 10, 108}, {16, 47, 108}, {14, 25, 108}, {12, 40, 108}, {13, 60, 92},
    {14, 287, 108}, {19, 9, 124}, {17, 77, 108}, {18, 153, 124}, {17, 133, 108},
    {19, 61, 60}, {18, 303, 124}, {20, 15, 124}, {18, 303, 28},
};

const map_mark_t map_trail[MAP_TRAIL_MARKS] = {
    {2, 100, 1}, {4, 85, 1}, {6, 70, 1}, {8, 60, 2}, {9, 55, 2}, {10, 50, 2}, {11, 45, 2}, {12, 40, 3},
    {14, 39, 3}, {16, 38, 3}, {18, 37, 3}, {20, 37, 4}, {23, 65, 5}, {22, 90, 5}, {19, 115, 5},
};

/* The original's table starts at kind 6. */
const uint8_t kind_points[KIND_COUNT] = {0, 0, 0, 0, 0, 0,  0, 0,  5, 25, 0, 0,  0,  5, 5,
                                         1, 5, 0, 5, 5, 0, 25, 0, 30, 0, 0, 40, 35, 5};

const uint8_t sprite_frame_counts[SPRITE_COUNT] = {6, 13, 8, 8, 2, 1, 3,  8, 4, 4, 6, 1, 8, 4, 8,
                                                   6, 11, 4, 5, 4, 1, 2,  5, 4, 7, 1, 9, 7, 4, 11,
                                                   5, 8,  4, 8, 4, 6, 1,  7, 8, 4, 4, 13, 8, 8};

const uint8_t tile_counts[TILE_SET_COUNT] = {47, 44, 19, 85, 37, 51};
/* clang-format on */
