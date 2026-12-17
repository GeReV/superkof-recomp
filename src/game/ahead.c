#include "game/ahead.h"

#include <setjmp.h>

#include "game/room.h"

static jmp_buf way_out;

void ahead_leave(const game_t *g)
{
    if (g->ahead) {
        longjmp(way_out, 1);
    }
}

const scene_t *ahead_scene(const game_t *g)
{
    static game_t copy; /* too large for a DOS stack */

    if (g->scroll_in_next) {
        return NULL; /* the room is not on the screen yet */
    }
    copy = *g;
    copy.ahead = true;
    if (setjmp(way_out) != 0) {
        return NULL;
    }
    if (game_draw_update(&copy) || scene_count(&copy.scenes) == 0) {
        return NULL;
    }
    return scene_finished(&copy.scenes, 0);
}
