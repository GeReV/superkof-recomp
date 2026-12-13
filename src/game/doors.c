#include "game/doors.h"

#include <assert.h>

#include "game/level_data.h"
#include "game/player.h"
#include "game/wait.h"

static void flip_draw_page(struct game *g)
{
    render_set_draw_page(&g->renderer, (uint8_t)(1 - g->renderer.draw_page));
}

static void draw_door_step(struct game *g, const struct object *door, int door_frame)
{
    const struct object *player = &g->objects[PLAYER];

    render_playfield(&g->renderer, g->tile_set, &g->map, g->scroll_x, g->frame_counter);
    render_sprite(&g->renderer, game_sprite_frame(g, door->sprite, door_frame), door->x, door->y, g->scroll_x);
    render_sprite(&g->renderer, game_object_frame(g, player), player->x, player->y, g->scroll_x);
    p1_draw_companion(g);
}

/* lvl_EnterDoor, EMONKEY 1000:1c24 */
void lvl_enter_door(struct game *g, int index)
{
    const struct object *door = &g->objects[index];
    int frame_count = g->assets->sprites[door->sprite].frame_count;

    flip_draw_page(g);
    for (int step = 1; step <= frame_count + 1; step++) {
        flip_draw_page(g);
        draw_door_step(g, door, step <= frame_count ? step : frame_count); /* the last picture stays for two steps */
        render_show_page(&g->renderer, g->renderer.draw_page);
        wait_ms(g, DOOR_STEP_MS);
    }
    if (door->aux == DOOR_QUIT) {
        game_quit(g);
    }

    assert(door->aux >= 1 && door->aux <= WARP_COUNT);
    const struct warp *warp = &warps[door->aux];
    g->level = warp->level;
    g->entry_x = (uint16_t)warp->x;
    g->entry_y = (uint16_t)warp->y;
    g->entry_frame = g->objects[PLAYER].frame;
    g->entry_mode = ENTER_AT_POSITION;
}
