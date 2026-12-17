/* level_data.h: tables from the original executable. */
#ifndef SUPERKOF_GAME_LEVEL_DATA_H
#define SUPERKOF_GAME_LEVEL_DATA_H

#include <stdint.h>

#include "game/game.h"
#include "render/assets.h"

/* tile_LevelSetOffset, EMONKEY 1a0e:005a, as 0-based tile set numbers. */
extern const uint8_t level_tile_set[LEVEL_COUNT];

/* lvl_SpawnRateTable, EMONKEY 1a0e:00c4: one chance in this many of a new enemy at each update. */
enum {
    NO_SPAWNS = 100
};

extern const uint8_t level_spawn_rate[LEVEL_COUNT];

/* What each level starts with, in the order of spawning (lvl_SetupLevel, EMONKEY 1000:5dab). */
enum {
    PRESENT_BOSS_L8 = 1,
    PRESENT_BOSS_L12 = 2,
    PRESENT_BOSS_L16 = 3,
    PRESENT_BOSS_L20 = 4
};

typedef struct placement {
    uint8_t level;
    uint8_t flag; /* 0: always there; else only while present[flag] is true */
    int16_t x, y;
    uint8_t frame, sprite, kind, hp;
    uint8_t aux;    /* a door's id, or an item's flag */
    int16_t base_y; /* 0: not set */
} placement_t;

enum {
    PLACEMENT_COUNT = 124
};

extern const placement_t placements[PLACEMENT_COUNT];

/* map_WarpTable, EMONKEY 1a0e:0136: where doors 1 to 19 lead. */
enum {
    WARP_COUNT = 19
};

typedef struct warp {
    uint8_t level;
    int16_t x, y;
} warp_t;

extern const warp_t warps[WARP_COUNT + 1];

/* scr_MapTrail, EMONKEY 1a0e:00d8: the marks on the map for levels 2 to 16. */
enum {
    MAP_TRAIL_FIRST_LEVEL = 2,
    MAP_TRAIL_MARKS = 15
};

typedef struct map_mark {
    uint8_t col, y, frame;
} map_mark_t;

extern const map_mark_t map_trail[MAP_TRAIL_MARKS];

/* obj_KindPoints, EMONKEY 1a0e:0108: points for each hit point taken. */
extern const uint8_t kind_points[KIND_COUNT];

/* The frame and tile counts of the art in MONKEY.RSC. */
extern const uint8_t sprite_frame_counts[SPRITE_COUNT];
extern const uint8_t tile_counts[TILE_SET_COUNT];

#endif
