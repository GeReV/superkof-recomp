#include "game/hud.h"

enum { COLOR_BLACK = 0, COLOR_PANEL = 7, COLOR_SHADOW = 8 };

/* hud_DrawScreenLayout, EMONKEY 1000:72af */
void hud_draw_screen_layout(struct renderer *r)
{
    for (uint8_t page = 0; page < PAGE_COUNT; page++) {
        render_set_draw_page(r, page);
        render_show_page(r, (uint8_t)(1 - page));

        render_fill_columns(r, 0, 0, 39, 199, COLOR_PANEL);
        render_fill_pixels(r, 14, 14, 209, 177, COLOR_SHADOW);   /* around the playfield */
        render_fill_pixels(r, 222, 115, 305, 138, COLOR_SHADOW); /* energy */
        render_fill_pixels(r, 222, 154, 305, 176, COLOR_SHADOW); /* lives */
        render_fill_pixels(r, 222, 74, 305, 99, COLOR_SHADOW);   /* score */
        render_fill_pixels(r, 222, 14, 305, 58, COLOR_SHADOW);   /* items */

        render_fill_columns(r, 28, 156, 37, 174, COLOR_BLACK);
        render_fill_columns(r, 28, 117, 37, 136, COLOR_BLACK);
        render_fill_columns(r, 28, 76, 37, 97, COLOR_BLACK);
        render_fill_columns(r, 28, 16, 37, 56, COLOR_BLACK);
    }
}
