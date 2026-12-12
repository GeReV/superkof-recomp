/* level_data.h: per-level constants from the original executable. */
#ifndef SUPERKOF_GAME_LEVEL_DATA_H
#define SUPERKOF_GAME_LEVEL_DATA_H

#include <stdint.h>

#include "render/assets.h"

/* tile_LevelSetOffset, EMONKEY 1a0e:005a, as 0-based tile set numbers. */
extern const uint8_t level_tile_set[LEVEL_COUNT];

#endif
