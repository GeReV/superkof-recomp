#include "game/quick.h"

#include <stdlib.h>

#include "game/collision.h"
#include "game/motion.h"
#include "game/object.h"
#include "game/player.h"
#include "game/room.h"
#include "host/host.h"

enum {
    STEPS = 4, /* in an update */
    STEP_PIXELS = COLUMN_W / STEPS,
    BODY_W = 2 * COLUMN_W,
    BODY_H = 19,
    HIGHEST_Y = -10,
    MAX_FALL_SPEED = 14,
    MAX_CAMERA_STEP = 4,
    FOLLOWER_LOWER = 3,
    FOLLOWER_LOST = 4 * COLUMN_W, /* further away than it can be behind */
    LAST_LEVEL_ARENA_X = 50
};

static bool is_wanted(const struct game *g)
{
    return g->quick.on && !g->original;
}

bool quick_is_running(const struct game *g)
{
    return g->quick.running && g->objects[PLAYER].kind == KIND_PLAYER;
}

void quick_reset(struct game *g)
{
    bool on = g->quick.on;
    struct quick fresh = {0};

    g->quick = fresh;
    g->quick.on = on;
}

static int player_pixel_x(const struct game *g)
{
    return g->objects[PLAYER].x * COLUMN_W + g->quick.beside;
}

static void set_player_pixel_x(struct game *g, int x)
{
    enum { POSITIVE = 64 * COLUMN_W }; /* C rounds towards 0, and this has to round down */
    int column = (x + COLUMN_W / 2 + POSITIVE) / COLUMN_W - POSITIVE / COLUMN_W;

    g->objects[PLAYER].x = (int16_t)column;
    g->quick.beside = (int8_t)(x - column * COLUMN_W);
}

static struct quick_place place_now(const struct game *g, int32_t camera)
{
    struct quick_place place;

    place.x = player_pixel_x(g);
    place.y = g->objects[PLAYER].y;
    place.camera = camera;
    return place;
}

static struct follower_place follow_me(const struct game *g)
{
    struct follower_place place;

    place.x = player_pixel_x(g);
    place.y = g->objects[PLAYER].y;
    place.player_frame = g->objects[PLAYER].frame;
    return place;
}

void quick_restart_path(struct game *g)
{
    struct quick *q = &g->quick;

    for (int i = 0; i < FOLLOWER_STEPS; i++) {
        q->path[i] = follow_me(g);
    }
    q->path_next = 0;
    q->follower_from = q->follower_to = q->path[0];
}

/* A path from where the original's rules have the follower. */
static void lead_to_player(struct game *g)
{
    struct quick *q = &g->quick;
    const struct object *follower = &g->objects[FOLLOWER];

    quick_restart_path(g);
    int32_t way_x = q->follower_to.x - follower->x * COLUMN_W;
    int32_t way_y = q->follower_to.y - (follower->y - FOLLOWER_LOWER);
    if (labs((long)way_x) > FOLLOWER_LOST || labs((long)way_y) > FOLLOWER_LOST) {
        return;
    }
    for (int i = 0; i < FOLLOWER_STEPS; i++) {
        q->path[i].x -= way_x * (FOLLOWER_STEPS - 1 - i) / FOLLOWER_STEPS;
        q->path[i].y -= way_y * (FOLLOWER_STEPS - 1 - i) / FOLLOWER_STEPS;
    }
    q->follower_to.x -= way_x;
    q->follower_to.y -= way_y;
    q->follower_from = q->follower_to;
}

static bool is_in_the_air(uint8_t follower_frame)
{
    return follower_frame == 3 || follower_frame == 6;
}

/* Moves when the player does, and on until it has landed, like p1_update_follower. */
static void move_follower(struct game *g)
{
    struct quick *q = &g->quick;
    bool moved = q->to.x != q->from.x || q->to.y != q->from.y;

    q->follower_from = q->follower_to;
    if (moved || is_in_the_air(player_follower_frame(q->follower_to.player_frame))) {
        q->follower_to = q->path[q->path_next];
        q->path[q->path_next] = follow_me(g);
        q->path_next = (uint8_t)((q->path_next + 1) % FOLLOWER_STEPS);
    }
}

void quick_wait_begins(struct game *g)
{
    struct quick *q = &g->quick;

    /* Before a room's first update, the camera still stands where the last room had it. */
    if (!q->running && is_wanted(g) && scene_count(&g->scenes) > 0) {
        quick_reset(g);
        q->running = true;
        q->from = q->to = place_now(g, g->scroll_x * COLUMN_W);
        q->clock_ms = host_time_ms();
        lead_to_player(g);
    } else if (q->running && !is_wanted(g) && q->beside == 0) {
        q->running = false; /* the original's rules only know whole columns */
    }
}

static int move_key(uint8_t scan_code)
{
    switch (scan_code) {
    case SCAN_LEFT:
        return QUICK_LEFT;
    case SCAN_RIGHT:
        return QUICK_RIGHT;
    case SCAN_UP:
        return QUICK_UP;
    default:
        return -1;
    }
}

bool quick_key_up(const struct game *g, uint8_t scan_code)
{
    return move_key(scan_code) >= 0 && quick_is_running(g);
}

static bool overlaps_sideways(const struct block *block, int x)
{
    return block->left * COLUMN_W <= x + BODY_W - 1 && block->right * COLUMN_W + COLUMN_W - 1 >= x;
}

/* Like obj_move_x_collide. Returns how far the player came. */
static int move_x(struct game *g, int distance)
{
    int x = player_pixel_x(g);
    int y = g->objects[PLAYER].y;

    for (int i = 1; i <= g->block_count; i++) {
        const struct block *block = &g->blocks[i];
        int left = block->left * COLUMN_W;
        int right = block->right * COLUMN_W + COLUMN_W - 1;
        if (block->coll_class != CLASS_SOLID || block->top > y + BODY_H - 1 || block->bottom < y) {
            continue;
        }
        if (distance > 0 && left > x + BODY_W - 1 && left <= x + BODY_W - 1 + distance) {
            distance = left - (x + BODY_W);
        } else if (distance < 0 && right < x && right >= x + distance) {
            distance = right + 1 - x;
        }
    }
    set_player_pixel_x(g, x + distance);
    return distance;
}

/* Like obj_move_y_collide. Returns how far the player came. */
static int move_y(struct game *g, int distance)
{
    int x = player_pixel_x(g);
    int y = g->objects[PLAYER].y;

    if (distance < 0 && y + distance < HIGHEST_Y) {
        distance = y > HIGHEST_Y ? HIGHEST_Y - y : 0;
    }
    for (int i = 1; i <= g->block_count; i++) {
        const struct block *block = &g->blocks[i];
        bool floor = block->coll_class == CLASS_SOLID || block->coll_class == CLASS_PLATFORM ||
                     block->coll_class == CLASS_ENEMY;
        if (!overlaps_sideways(block, x)) {
            continue;
        }
        if (distance > 0 && floor && block->top > y + BODY_H - 1 && block->top <= y + BODY_H - 1 + distance) {
            distance = block->top - (y + BODY_H);
        } else if (distance < 0 && block->coll_class == CLASS_SOLID && block->bottom < y &&
                   block->bottom >= y + distance) {
            distance = block->bottom + 1 - y;
        }
    }
    g->objects[PLAYER].y = (int16_t)(y + distance);
    return distance;
}

/* Like obj_probe_ground, but an item or a door never hides the floor. Monsters come first, as there. */
static void probe_ground(struct game *g)
{
    struct object *player = &g->objects[PLAYER];
    int x = player_pixel_x(g);

    player->ground_class = CLASS_NONE;
    for (int i = 1; i <= g->block_count; i++) {
        const struct block *block = &g->blocks[i];
        uint8_t coll_class = block->coll_class;
        if ((coll_class == CLASS_ENEMY || coll_class == CLASS_SOLID || coll_class == CLASS_PLATFORM) &&
            block->top == player->y + BODY_H && overlaps_sideways(block, x)) {
            player->ground_class = coll_class;
            player->ground_block = (uint8_t)i;
            return;
        }
    }
}

/* What is under the feet ends a fall, or throws the player up again. */
static void meet_ground(struct game *g)
{
    struct object *player = &g->objects[PLAYER];

    probe_ground(g);
    if (obj_is_on_ground(player)) {
        player->dy = 0;
        g->quick.fall_step = 0;
    } else if (player->ground_class == CLASS_ENEMY) {
        g->quick.stomped_id = g->objects[player->ground_block + 1].id;
        player_stomp(g, player);
        player->ground_class = CLASS_NONE;
        g->quick.fall_step = 0;
    }
}

/* Of the way that the speed makes in an update. Rounded up, so that a fall starts at once and a narrow gap catches the
 * player before the next step leads away from it. */
static int way_after(int speed, int steps)
{
    int way = ((speed < 0 ? -speed : speed) * steps + STEPS - 1) / STEPS;
    return speed < 0 ? -way : way;
}

static void jump_and_fall(struct game *g, bool up)
{
    struct object *player = &g->objects[PLAYER];
    struct quick *q = &g->quick;

    if (q->fall_step == 0) {
        if (player->dy == 0) {
            meet_ground(g);
            if (obj_is_on_ground(player)) {
                return;
            }
        }
        if (player->dy < MAX_FALL_SPEED) {
            player->dy = (int8_t)(player->dy + (up && player->dy < 0 ? 1 : 2));
        }
        q->fallen = 0;
        q->blocked = false;
    }
    int distance = way_after(player->dy, q->fall_step + 1) - way_after(player->dy, q->fall_step);
    int moved = move_y(g, distance);
    q->fallen = (int8_t)(q->fallen + moved);
    q->fall_step = (uint8_t)((q->fall_step + 1) % STEPS);
    if (player->dy < 0 || q->blocked) {
        player->ground_class = CLASS_NONE; /* on the way up past a platform is not on it */
        if (moved != distance) {
            player->dy = q->fallen; /* as the original does, so the player stays up there for a while */
            q->blocked = true;
        }
        bool is_over = q->fall_step == 0 && player->dy == 0;
        if (!is_over) {
            return;
        }
    }
    meet_ground(g);
}

/* The same rules as scroll_to_player, in pixels. */
static int32_t follow_with_camera(const struct game *g, int32_t camera)
{
    int32_t x = player_pixel_x(g);
    int32_t last = (g->map.width * 2 - PLAYFIELD_COLS) * COLUMN_W;
    int32_t target = camera;

    if (g->level == LEVEL_COUNT && g->objects[PLAYER].x > LAST_LEVEL_ARENA_X) {
        target = g->scroll_x * COLUMN_W;
    } else if (x - camera > 14 * COLUMN_W) {
        target = x - 14 * COLUMN_W;
    } else if (x - camera < 8 * COLUMN_W) {
        target = x - 8 * COLUMN_W;
    }
    if (target < 0) {
        target = 0;
    }
    if (target > last) {
        target = last;
    }
    if (target > camera + MAX_CAMERA_STEP) {
        return camera + MAX_CAMERA_STEP;
    }
    if (target < camera - MAX_CAMERA_STEP) {
        return camera - MAX_CAMERA_STEP;
    }
    return target;
}

static bool take_key(struct game *g, enum quick_key key, uint8_t scan_code)
{
    bool pressed = is_wanted(g) && (g->keys.down[scan_code] || g->quick.tapped[key]);
    g->quick.tapped[key] = false;
    return pressed;
}

static void take_step(struct game *g, uint32_t time)
{
    struct object *player = &g->objects[PLAYER];
    struct quick *q = &g->quick;
    int right = take_key(g, QUICK_RIGHT, SCAN_RIGHT);
    int left = take_key(g, QUICK_LEFT, SCAN_LEFT);
    bool up = take_key(g, QUICK_UP, SCAN_UP);
    int direction = right - left;

    if (!quick_is_running(g) || player->hp == 0 || game_is_room_left(g)) {
        return; /* beyond the edge there is no floor */
    }
    if (direction == 0 && q->beside != 0) {
        direction = q->direction; /* on to the next column */
    }
    q->direction = (int8_t)direction;

    coll_build_object_blocks(g);
    coll_add_map_blocks_around(g, PLAYER);
    if (up && obj_is_on_ground(player) && player->dy == 0) {
        player->dy = player_jump_speed(g);
        q->fall_step = 0;
    }
    int moved = move_x(g, direction * STEP_PIXELS);
    jump_and_fall(g, up);

    player->dx = (int8_t)(moved != 0 ? direction : 0);
    q->walked = (uint8_t)(q->walked + STEP_PIXELS);
    player_choose_frame(g, player, q->walked >= COLUMN_W);
    if (q->walked >= COLUMN_W) {
        q->walked = 0;
    }
    q->from = q->to;
    q->to = place_now(g, follow_with_camera(g, q->to.camera));
    q->step_ms = time;
    move_follower(g);
}

/* Nothing would happen in a step without a key. */
static bool is_resting(const struct game *g)
{
    const struct object *player = &g->objects[PLAYER];
    const struct quick *q = &g->quick;

    return q->direction == 0 && q->beside == 0 && player->dy == 0 && q->fall_step == 0 && obj_is_on_ground(player);
}

void quick_key_down(struct game *g, uint8_t scan_code)
{
    int key = move_key(scan_code);

    if (key < 0 || !quick_is_running(g)) {
        return;
    }
    g->quick.tapped[key] = true;
    if (is_resting(g)) {
        g->quick.clock_ms = host_time_ms(); /* the first step comes at once */
        g->quick.step = 0;
    }
}

bool quick_take_steps(struct game *g)
{
    const struct object *player = &g->objects[PLAYER];
    struct quick *q = &g->quick;
    int x = player->x;
    uint8_t frame = player->frame;

    if (!quick_is_running(g)) {
        return false;
    }
    if ((int32_t)(host_time_ms() - q->clock_ms) > 2 * UPDATE_MS) {
        q->clock_ms = host_time_ms(); /* after a pause */
        q->step = 0;
    }
    for (;;) {
        uint32_t due = q->clock_ms + q->step * (uint32_t)UPDATE_MS / STEPS;
        if (!quick_is_running(g) || (int32_t)(host_time_ms() - due) < 0) {
            break;
        }
        take_step(g, due);
        if (++q->step == STEPS) {
            q->step = 0;
            q->clock_ms += UPDATE_MS;
        }
    }
    return player->x != x || player->frame != frame;
}

static bool moves_with_player(uint32_t id)
{
    return id == ID_PLAYER || id == ID_COMPANION;
}

static bool is_parallax(uint32_t id)
{
    return id >= ID_PARALLAX && id < ID_PARALLAX + MAX_PARALLAX_LAYERS;
}

void quick_hold_player(struct scene *next, const struct scene *current)
{
    next->scroll_x = current->scroll_x;
    for (int i = 0; i < next->count; i++) {
        struct scene_sprite *sprite = &next->sprites[i];
        if (!moves_with_player(sprite->id) && !is_parallax(sprite->id)) {
            continue;
        }
        for (int j = 0; j < current->count; j++) {
            if (current->sprites[j].id == sprite->id) {
                sprite->x = current->sprites[j].x;
                sprite->y = current->sprites[j].y;
                if (is_parallax(sprite->id)) {
                    *sprite = current->sprites[j]; /* its picture and its offset belong together */
                }
                break;
            }
        }
    }
}

void quick_place_player(const struct game *g, struct slide *slide, uint32_t time)
{
    const struct quick *q = &g->quick;
    int32_t passed = (int32_t)(time - q->step_ms) * STEPS;

    if (passed < 0) {
        passed = 0;
    }
    if (passed > UPDATE_MS || !motion_is_smooth(g)) {
        passed = UPDATE_MS;
    }
    int32_t x = q->from.x + (q->to.x - q->from.x) * passed / UPDATE_MS;
    int32_t y = q->from.y + (q->to.y - q->from.y) * passed / UPDATE_MS;
    int32_t camera = q->from.camera + (q->to.camera - q->from.camera) * passed / UPDATE_MS;

    slide->from_scroll_x = slide->to.scroll_x = camera;
    for (int i = 0; i < slide->to.count; i++) {
        struct scene_sprite *sprite = &slide->to.sprites[i];
        if (moves_with_player(sprite->id)) {
            sprite->x = x;
            sprite->y = y;
        } else if (sprite->id == ID_FOLLOWER) {
            const struct follower_place *from = &q->follower_from;
            const struct follower_place *to = &q->follower_to;
            sprite->x = from->x + (to->x - from->x) * passed / UPDATE_MS;
            sprite->y = from->y + (to->y - from->y) * passed / UPDATE_MS + FOLLOWER_LOWER;
            sprite->frame = game_sprite_frame(g, g->objects[FOLLOWER].sprite, player_follower_frame(to->player_frame));
        } else if (is_parallax(sprite->id)) {
            const struct parallax_layer *layer = &g->parallax[sprite->id - ID_PARALLAX];
            int frames = g->assets->sprites[layer->sprite].frame_count;
            sprite->x = layer->base_x * COLUMN_W + camera * (frames - 1) / frames;
        } else {
            continue;
        }
        slide->from_x[i] = sprite->x;
        slide->from_y[i] = sprite->y;
    }
}
