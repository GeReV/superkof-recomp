#include "game/player.h"

enum { SPRITE_PLAYER = 1, SPRITE_COMPANION = 32, SPRITE_COMPANION_FLASHING = 39 };

enum {
    FRAME_JUMP_RIGHT = 4,
    FRAME_JUMP_LEFT = 8,
    FRAME_SHOOT_RIGHT = 9,
    FRAME_SHOOT_LEFT = 10,
    FRAME_SHOOT_UP_RIGHT = 11,
    FRAME_SHOOT_UP_LEFT = 12,
    FRAME_DEAD = 13
};

/* p1_DrawCompanion, EMONKEY 1000:1b52. Its two pictures take turns with the pages. */
void p1_draw_companion(struct game *g)
{
    const struct object *player = &g->objects[PLAYER];
    uint8_t frame = player->frame;
    int x, y = player->y;
    int first_frame;

    if (frame == FRAME_DEAD) {
        return;
    }
    if (frame <= FRAME_JUMP_RIGHT || frame == FRAME_SHOOT_RIGHT || frame == FRAME_SHOOT_UP_RIGHT) {
        x = player->x - 1;
        first_frame = 1;
    } else {
        x = player->x + 2;
        first_frame = 3;
    }

    switch (frame) {
    case FRAME_SHOOT_RIGHT:
        y--;
        break;
    case FRAME_SHOOT_LEFT:
        x += 2;
        y--;
        break;
    case FRAME_JUMP_RIGHT:
    case FRAME_JUMP_LEFT:
        y -= 3;
        break;
    case FRAME_SHOOT_UP_RIGHT:
    case FRAME_SHOOT_UP_LEFT:
        y += 10;
        break;
    default:
        break;
    }

    int sprite = player->sprite == SPRITE_PLAYER ? SPRITE_COMPANION : SPRITE_COMPANION_FLASHING;
    render_sprite(&g->renderer, game_sprite_frame(g, sprite, first_frame + g->renderer.draw_page), x, y, g->scroll_x);
}
