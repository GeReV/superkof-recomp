#include "game/title.h"

#include "game/player.h"
#include "game/quick.h"
#include "game/screens.h"
#include "game/wait.h"

enum { SPRITE_PLAYER = 1, SPRITE_EDGE = 31, SPRITE_PLAYER_FLASHING = 41 };
enum { LEADER, WALKER_COUNT = 4, FLYER_COUNT = 3 };

struct actor {
    int16_t x, y;
    uint8_t phase, sprite, frame;
    int8_t dy, dx;
};

struct title_scene {
    struct actor walkers[WALKER_COUNT]; /* walkers[LEADER] is the player */
    struct actor flyers[FLYER_COUNT];
};

/* Bounces a flyer between the edges and flaps its wings: frames 1 2 3 2 to the right, 4 5 6 5 to the left. */
static void move_flyer(struct actor *flyer)
{
    if (flyer->x < 1) {
        flyer->dx = 1;
    } else if (flyer->x > 22) {
        flyer->dx = -1;
    }
    if (flyer->y < 10) {
        flyer->dy = 4;
    } else if (flyer->y >= 70) {
        flyer->dy = -4;
    }
    flyer->x = (int16_t)(flyer->x + flyer->dx);
    flyer->y = (int16_t)(flyer->y + flyer->dy);

    uint8_t first = flyer->dx > 0 ? 1 : 4;
    if (flyer->frame == first) {
        flyer->frame = (uint8_t)(first + 1);
        flyer->phase = 1;
    } else if (flyer->frame == first + 1) {
        flyer->frame = (uint8_t)(flyer->phase == 1 ? first + 2 : first);
    } else if (flyer->frame == first + 2) {
        flyer->frame = (uint8_t)(first + 1);
        flyer->phase = 0;
    } else {
        flyer->frame = first;
    }
}

static void draw_at(struct game *g, uint32_t id, int sprite, int number, int x, int y)
{
    enum { SPRITE_BOSS = 26 };
    const struct sprite_frame *frame = game_sprite_frame(g, sprite, number);

    if (sprite == SPRITE_BOSS) {
        /* Its arm grows to the left, so its place is its right edge. */
        game_draw_sprite(g, id, frame, x + frame->cols, y, -frame->cols, 0);
    } else {
        game_draw_sprite(g, id, frame, x, y, 0, 0);
    }
}

/* attract_DrawSceneFrame, EMONKEY 1000:2a24. The edges hide the player walking in and out. */
static void show_scene(struct game *g, struct title_scene *scene, int walker_count, bool with_edges)
{
    const struct actor *leader = &scene->walkers[LEADER];
    struct object *player = &g->objects[PLAYER];

    render_set_draw_page(&g->renderer, (uint8_t)(1 - g->renderer.draw_page));
    wait_update(g, PLACE_TITLE);

    player->x = leader->x;
    player->y = leader->y;
    player->frame = leader->frame;
    player->sprite = leader->sprite;

    render_picture(&g->renderer, &g->assets->pictures[PICTURE_TITLE]);
    scene_begin_picture(&g->scenes, &g->assets->pictures[PICTURE_TITLE]);
    for (int i = walker_count - 1; i >= 0; i--) {
        const struct actor *walker = &scene->walkers[i];
        uint32_t id = i == LEADER ? ID_PLAYER : (uint32_t)(ID_TITLE_WALKER + i - 1);
        draw_at(g, id, walker->sprite, walker->frame, walker->x, walker->y);
        if (walker->sprite == SPRITE_PLAYER || walker->sprite == SPRITE_PLAYER_FLASHING) {
            p1_draw_companion(g);
        }
    }
    if (with_edges) {
        draw_at(g, ID_NONE, SPRITE_EDGE, 7, 0, 93);
        draw_at(g, ID_NONE, SPRITE_EDGE, 8, 22, 93);
    }
    for (int i = 0; i < FLYER_COUNT; i++) {
        struct actor *flyer = &scene->flyers[i];
        draw_at(g, (uint32_t)(ID_TITLE_FLYER + i), flyer->sprite, flyer->frame, flyer->x, flyer->y);
        move_flyer(flyer);
    }
    scene_end(&g->scenes);
    render_show_page(&g->renderer, g->renderer.draw_page);
}

static void place(struct actor *actor, int x, int y, uint8_t sprite, uint8_t frame)
{
    actor->x = (int16_t)x;
    actor->y = (int16_t)y;
    actor->sprite = sprite;
    actor->frame = frame;
}

/* Two frames that take turns add up to a fixed sum. */
static void swap_frame(struct actor *actor, int sum)
{
    actor->frame = (uint8_t)(sum - actor->frame);
}

static void start_flyers(struct title_scene *scene)
{
    place(&scene->flyers[0], 0, 0, 3, 1);
    place(&scene->flyers[1], 12, 70, 42, 1);
    scene->flyers[1].dx = 1;
    place(&scene->flyers[2], 23, 35, 43, 1);
    scene->flyers[2].dy = 4;
}

static void player_walks_right(struct game *g, struct title_scene *scene)
{
    struct actor *player = &scene->walkers[LEADER];

    place(player, -2, 111, SPRITE_PLAYER, 1);
    while (!keys_pending(&g->keys) && player->x <= 26) {
        show_scene(g, scene, 1, true);
        swap_frame(player, 3);
        player->x++;
    }
}

static void player_runs_from_one(struct game *g, struct title_scene *scene)
{
    struct actor *player = &scene->walkers[LEADER];
    struct actor *chaser = &scene->walkers[1];

    player->frame = 5; /* goes on from where the last scene left it */
    player->y = 130;
    place(chaser, 27, 130, 14, 3);
    while (!keys_pending(&g->keys) && chaser->x >= -2) {
        show_scene(g, scene, 2, false);
        swap_frame(player, 11);
        swap_frame(chaser, 7);
        player->x = (int16_t)(player->x - 2);
        chaser->x--;
    }
}

static void player_hops_on_one(struct game *g, struct title_scene *scene)
{
    struct actor *player = &scene->walkers[LEADER];
    struct actor *walker = &scene->walkers[1];

    place(player, -2, 110, player->sprite, 3);
    player->dy = -8;
    place(walker, -2, walker->y, walker->sprite, 1);
    while (!keys_pending(&g->keys) && player->x <= 26) {
        show_scene(g, scene, 2, false);
        swap_frame(walker, 3);
        player->y = (int16_t)(player->y + player->dy);
        player->dy = (int8_t)(player->dy + 2);
        if (player->dy > 8) {
            player->dy = -8;
        }
        player->frame = player->dy < 0 ? 3 : 4;
        player->x++;
        walker->x++;
    }
}

static void player_runs_from_three(struct game *g, struct title_scene *scene)
{
    struct actor *walkers = scene->walkers;

    place(&walkers[LEADER], 25, 130, walkers[LEADER].sprite, 5);
    place(&walkers[1], 26, 100, 35, 2);
    place(&walkers[2], 28, 130, 10, 2);
    place(&walkers[3], 30, 100, 19, 1);
    while (!keys_pending(&g->keys) && walkers[3].x >= -2) {
        show_scene(g, scene, 4, false);
        swap_frame(&walkers[LEADER], 11);
        walkers[LEADER].x = (int16_t)(walkers[LEADER].x - 2);
        walkers[1].x--;
        walkers[2].x--;
        walkers[3].x--;
    }
}

static void player_chases_three(struct game *g, struct title_scene *scene)
{
    struct actor *walkers = scene->walkers;

    place(&walkers[LEADER], -7, walkers[LEADER].y, SPRITE_PLAYER_FLASHING, 1);
    place(&walkers[1], -6, walkers[1].y, walkers[1].sprite, 1);
    place(&walkers[2], -4, walkers[2].y, walkers[2].sprite, 1);
    place(&walkers[3], -2, walkers[3].y, walkers[3].sprite, 2);
    while (!keys_pending(&g->keys) && walkers[LEADER].x <= 26) {
        show_scene(g, scene, 4, false);
        walkers[LEADER].sprite = (uint8_t)(SPRITE_PLAYER + SPRITE_PLAYER_FLASHING - walkers[LEADER].sprite);
        swap_frame(&walkers[LEADER], 3);
        walkers[LEADER].x++;
        walkers[1].x = (int16_t)(walkers[1].x + 2);
        walkers[2].x = (int16_t)(walkers[2].x + 2);
        walkers[3].x = (int16_t)(walkers[3].x + 2);
    }
}

/* attract_StepWalkerLeft, EMONKEY 1000:2d58 */
static void step_boss_left(struct actor *boss)
{
    if (boss->frame == 1) {
        boss->frame = 2;
        boss->phase = 1;
        boss->x--;
    } else if (boss->frame == 3) {
        boss->frame = 2;
        boss->phase = 0;
    } else if (boss->phase == 0) {
        boss->frame = 1;
        boss->x++;
    } else {
        boss->frame = 3;
    }
    boss->x--;
}

static void player_runs_from_boss(struct game *g, struct title_scene *scene)
{
    struct actor *player = &scene->walkers[LEADER];
    struct actor *boss = &scene->walkers[1];

    place(player, 26, player->y, SPRITE_PLAYER, 5);
    place(boss, 27, 80, 26, 1);
    boss->phase = 0;
    while (!keys_pending(&g->keys) && boss->x >= -10) {
        show_scene(g, scene, 2, false);
        swap_frame(player, 11);
        step_boss_left(boss);
        player->x = (int16_t)(player->x - 2);
    }
}

static void player_walks_with_monkey(struct game *g, struct title_scene *scene)
{
    struct actor *player = &scene->walkers[LEADER];
    struct actor *monkey = &scene->walkers[1];

    place(player, -2, 111, player->sprite, 1);
    place(monkey, -5, 114, 0, 1);
    while (!keys_pending(&g->keys) && monkey->x <= 26) {
        show_scene(g, scene, 2, true);
        swap_frame(player, 3);
        monkey->frame = (uint8_t)(3 - player->frame);
        player->x++;
        monkey->x++;
    }
}

static void player_walks_left(struct game *g, struct title_scene *scene)
{
    struct actor *player = &scene->walkers[LEADER];

    place(player, 26, 130, player->sprite, 5);
    while (!keys_pending(&g->keys) && player->x >= -2) {
        show_scene(g, scene, 1, false);
        swap_frame(player, 11);
        player->x--;
    }
}

/* attract_RunTitleLoop, EMONKEY 1000:2dc8 */
void attract_run_title_loop(struct game *g)
{
    struct title_scene scene = {0};

    render_set_draw_page(&g->renderer, 1);
    render_show_page(&g->renderer, 0);
    render_picture(&g->renderer, &g->assets->pictures[PICTURE_TITLE]);
    scr_scroll_in(g);
    keys_flush(&g->keys);
    g->scroll_x = 0;
    quick_reset(g);
    scene_reset(&g->scenes);

    do {
        start_flyers(&scene);
        player_walks_right(g, &scene);
        player_runs_from_one(g, &scene);
        player_hops_on_one(g, &scene);
        player_runs_from_three(g, &scene);
        player_chases_three(g, &scene);
        player_runs_from_boss(g, &scene);
        player_walks_with_monkey(g, &scene);
        player_walks_left(g, &scene);
    } while (!keys_pending(&g->keys));

    g->last_key = keys_take(&g->keys);
}
