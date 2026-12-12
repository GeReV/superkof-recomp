#include "game/level_data.h"

const uint8_t level_tile_set[LEVEL_COUNT] = {3, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4, 5, 5, 5, 5};

/* The original's table starts at kind 6. */
const uint8_t kind_points[KIND_COUNT] = {0, 0, 0, 0, 0, 0,  0, 0,  5, 25, 0, 0,  0,  5, 5,
                                         1, 5, 0, 5, 5, 0, 25, 0, 30, 0, 0, 40, 35, 5};

const uint8_t sprite_frame_counts[SPRITE_COUNT] = {6, 13, 8, 8, 2, 1, 3,  8, 4, 4, 6, 1, 8, 4, 8,
                                                   6, 11, 4, 5, 4, 1, 2,  5, 4, 7, 1, 9, 7, 4, 11,
                                                   5, 8,  4, 8, 4, 6, 1,  7, 8, 4, 4, 13, 8, 8};

const uint8_t tile_counts[TILE_SET_COUNT] = {47, 44, 19, 85, 37, 51};
