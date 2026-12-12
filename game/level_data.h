/* level_data.h: tables from the original executable. */
#ifndef SUPERKOF_GAME_LEVEL_DATA_H
#define SUPERKOF_GAME_LEVEL_DATA_H

#include <stdint.h>

#include "game/types.h"
#include "render/assets.h"

/* tile_LevelSetOffset, EMONKEY 1a0e:005a, as 0-based tile set numbers. */
extern const uint8_t level_tile_set[LEVEL_COUNT];

/* obj_KindPoints, EMONKEY 1a0e:0108: points for each hit point taken. */
extern const uint8_t kind_points[KIND_COUNT];

/* The frame and tile counts of the art in MONKEY.RSC. */
extern const uint8_t sprite_frame_counts[SPRITE_COUNT];
extern const uint8_t tile_counts[TILE_SET_COUNT];

#endif
