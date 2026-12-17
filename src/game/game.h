/* game.h: the whole state of the game. */
#ifndef SUPERKOF_GAME_GAME_H
#define SUPERKOF_GAME_GAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "game/keys.h"
#include "game/pacer.h"
#include "game/scores.h"
#include "game/types.h"
#include "render/render.h"
#include "render/scene.h"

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

enum {
    DEFAULT_FPS = 30,
    FASTER_FPS = 60,
    MIN_FPS = 10,
    MAX_FPS = 500
};

/* How the player came into the room, or left it. */
typedef enum entry_mode {
    ENTER_FROM_RIGHT,
    ENTER_FROM_LEFT,
    ENTER_AT_POSITION,
    ENTER_AFTER_DEATH
} entry_mode_t;

typedef enum game_place {
    PLACE_ROOM,
    PLACE_TITLE
} game_place_t;

typedef struct game game_t;

/* For the trace runner in tests/. All NULL in the real game. */
typedef struct game_hooks {
    void *context;
    bool (*before_update)(game_t *g, game_place_t place, void *context); /* true: leave the room */
    void (*before_key_wait)(game_t *g, void *context);
} game_hooks_t;

typedef struct game_options {
    uint32_t seed;
    const char *score_path;
    bool key_repeat; /* a held key is pressed again and again, as on a PC keyboard */
    bool original; /* starts with every improvement off; F9 switches between the original and the improved game */
    bool smooth; /* improvement: smooth motion in rooms, F8 */
    bool quick; /* improvement: fast movement of the player; not to be switched in play */
    unsigned fps; /* pictures a second of smooth motion; 0: DEFAULT_FPS */
    game_hooks_t hooks;
} game_options_t;

/* What slides while a room waits; see motion.h. */
typedef struct motion {
    slide_t slide;
    uint32_t start_ms, end_ms;
    bool active; /* the last picture shown was one of the slide */
    bool in_title; /* not in a room: no looking ahead */
    bool composed; /* since it became active, so that picture can be shown again */
    pacer_t pacer;
} motion_t;

typedef enum quick_key {
    QUICK_LEFT,
    QUICK_RIGHT,
    QUICK_UP,
    QUICK_KEY_COUNT
} quick_key_t;

/* In pixels of the level. */
typedef struct quick_place {
    int32_t x, y, camera;
} quick_place_t;

enum {
    FOLLOWER_STEPS = 8 /* how many steps the follower is behind the player */
};

/* Where the follower goes. */
typedef struct follower_place {
    int32_t x, y;
    uint8_t player_frame;
} follower_place_t;

/* Fast movement; see quick.h. */
typedef struct quick {
    bool on;      /* it is part of the improved game */
    bool running; /* it moves the player now */
    int8_t beside;    /* pixels from the player's column to the player */
    int8_t direction; /* of the last step */
    uint32_t clock_ms;   /* step number n comes n quarters of an update after this */
    uint8_t step;        /* the number of the next one, 0 to 3 */
    uint8_t fall_step;   /* the part of an update's fall or rise that comes next */
    int8_t fallen;       /* how far the earlier parts came */
    bool blocked;        /* something stopped one of them on the way up */
    uint32_t stomped_id; /* the monster landed on since the last update; 0: none */
    uint8_t walked;      /* pixels since the legs last changed */
    bool tapped[QUICK_KEY_COUNT]; /* pressed since the last step, perhaps released again */
    quick_place_t from, to;  /* the last step */
    uint32_t step_ms;             /* when it was due */
    follower_place_t path[FOLLOWER_STEPS]; /* the player's last places, a ring */
    uint8_t path_next;                          /* the oldest of them */
    follower_place_t follower_from, follower_to;
} quick_t;

/* The sign over the picture; see notice.h. */
typedef struct notice {
    char text[24]; /* empty: none yet */
    uint32_t start_ms;
} notice_t;

/* Who is who from one update to the next. Objects and shots get numbers from ID_FIRST_FREE on. */
typedef enum scene_id {
    ID_NONE,
    ID_PLAYER,
    ID_COMPANION,
    ID_FOLLOWER,
    ID_PARALLAX, /* and one more for each further layer */
    ID_TITLE_WALKER = 9, /* to 11 */
    ID_TITLE_FLYER = 12, /* to 14 */
    ID_FIRST_FREE = 16
} scene_id_t;

/* What is heard now. */
typedef struct sound_state {
    bool tune_playing;
    uint8_t tune;
    bool jingle; /* the extra-life jingle, which nothing cuts off in the improved game */
    uint32_t jingle_end_ms;
} sound_state_t;

struct game {
    const assets_t *assets;
    renderer_t renderer;
    keys_t keys;
    uint32_t random_seed;
    score_entry_t scores[SCORE_ENTRIES];
    const char *score_path;
    bool sound_on;

    /* waiting */
    game_hooks_t hooks;
    uint8_t last_tick; /* low byte of the tick count at the last update */
    bool key_repeat;
    uint8_t repeat_key; /* 0: none */
    uint32_t repeat_at_ms;
    bool original; /* all improvements are off, whatever they are set to */
    bool smooth;
    quick_t quick;
    uint32_t update_at_ms; /* when the tick of the last update began */

    /* the level */
    uint8_t level; /* 1 to 20 */
    const tile_set_t *tile_set;
    level_map_t map; /* a copy: the level 8 boss changes it */
    uint8_t spawn_rate;
    parallax_layer_t parallax[MAX_PARALLAX_LAYERS];
    uint8_t parallax_count;
    bool present[PRESENT_FLAGS + 1]; /* by flag number from 1: bosses 1 to 4, then items not yet taken */

    /* Objects keep the original's numbers. Slots past object_count keep their old values, and a new object inherits
     * what its spawning does not set. */
    object_t objects[OBJECT_SLOTS];
    uint8_t object_count; /* the follower is not counted: the last object is objects[object_count] */
    shot_t shots[MAX_SHOTS];
    uint8_t shot_count;
    block_t blocks[MAX_BLOCKS + 1]; /* from 1: in the player's turn, block n is object n + 1 */
    uint8_t block_count;

    /* the player */
    uint16_t entry_x, entry_y;
    uint8_t entry_frame, entry_mode;
    uint8_t lives;
    int32_t score, next_life_score;
    uint8_t invincible_timer, super_jump_timer;
    bool item_flags[ITEM_SLOT_COUNT];
    bool follower_on;
    trail_step_t trail[2];
    uint8_t trail_slot; /* 1 or 2 */

    /* the room being played */
    int16_t scroll_x;
    uint16_t frame_counter;
    uint8_t end_countdown;
    uint8_t last_key;
    bool help_request, score_changed, scroll_in_next;
    uint8_t sound_queue[SOUND_QUEUE_SIZE];
    uint8_t sound_queue_count;
    sound_state_t sound;

    /* smooth motion: written by the game, never read by it */
    notice_t notice;
    bool ahead; /* this is the copy that looks ahead: it must not wait, leave the program or make a sound */
    scene_recorder_t scenes;
    motion_t motion;
    bool picture_shown; /* a picture has covered the room during this update */
    uint32_t next_id;
};

/* Plays until the player quits, which ends the program: it never returns. The host must be open, with host_shutdown
 * registered through atexit. */
void game_run(const assets_t *assets, const game_options_t *options);

/* Ends the program. */
void game_quit(const game_t *g);

/* Frame numbers start at 1. A number the sprite lacks gives an empty frame, which draws nothing. */
const sprite_frame_t *game_sprite_frame(const game_t *g, int sprite, int frame);

/* The frame an object shows now. */
const sprite_frame_t *game_object_frame(const game_t *g, const object_t *object);

/* A new identity for an object or a shot. */
uint32_t game_new_id(game_t *g);

/* Draws a sprite in the room being played, at x, y moved by the offset, and records it for smooth motion: the position
 * slides from update to update, the offset does not. Units are columns and pixels, as everywhere. */
void game_draw_sprite(game_t *g, uint32_t id, const sprite_frame_t *frame, int x, int y, int offset_x, int offset_y);

/* Refuses art whose frame or tile counts differ from the original's, because animations time parts of the game. */
bool game_check_assets(const assets_t *assets, char *error, size_t error_size);

#endif
