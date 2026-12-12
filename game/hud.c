#include "game/hud.h"

#include <stdio.h>
#include <stdlib.h>

enum { COLOR_BLACK = 0, COLOR_PANEL = 7, COLOR_SHADOW = 8 };

enum {
    SPRITE_PLAYER = 1,
    SPRITE_ENERGY = 5,
    SPRITE_ITEMS = 16,
    PANEL_COL = 28, /* left edge of every box */
    SCORE_DIGITS = 5
};

static void flip_draw_page(struct game *g)
{
    render_set_draw_page(&g->renderer, (uint8_t)(1 - g->renderer.draw_page));
}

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

/* hud_DrawScore, EMONKEY 1000:0958. A longer score shows its first five digits. */
void hud_draw_score(struct game *g)
{
    char digits[16];
    snprintf(digits, sizeof digits, "%0*ld", SCORE_DIGITS, (long)g->score);

    for (int pass = 0; pass < PAGE_COUNT; pass++) {
        flip_draw_page(g);
        for (int i = 0; i < SCORE_DIGITS; i++) {
            if (digits[i] >= '0' && digits[i] <= '9') {
                const struct sprite_frame *digit = &g->assets->digits[digits[i] - '0'];
                render_image(&g->renderer, PANEL_COL + i * 2, 78, &digit->view, DRAW_OPAQUE);
            }
        }
    }
}

/* hud_RefillEnergyBar, EMONKEY 1000:0a6b. Every other segment sits one pixel lower, and the pages take turns. */
void hud_refill_energy_bar(struct game *g)
{
    const struct sprite_frame *segment = game_sprite_frame(g, SPRITE_ENERGY, 1);

    for (int pass = 0; pass < PAGE_COUNT; pass++) {
        flip_draw_page(g);
        for (int i = 1; i <= FULL_ENERGY; i++) {
            int y = 118 + abs(g->renderer.draw_page - i % 2);
            render_image(&g->renderer, PANEL_COL - 1 + i, y, &segment->view, DRAW_OPAQUE);
        }
    }
    g->objects[PLAYER].hp = FULL_ENERGY;
}

/* hud_DrainEnergyBar, EMONKEY 1000:0b17 */
void hud_drain_energy_bar(struct game *g, uint8_t amount)
{
    struct object *player = &g->objects[PLAYER];
    int end = PANEL_COL + player->hp;

    for (int pass = 0; pass < PAGE_COUNT; pass++) {
        flip_draw_page(g);
        render_fill_columns(&g->renderer, end - amount, 117, end - 1, 136, COLOR_BLACK);
    }
    player->hp = (uint8_t)(player->hp - amount);
}

/* p1_DrainEnergy, EMONKEY 1000:1f06 */
void p1_drain_energy(struct game *g, uint8_t amount)
{
    uint8_t hp = g->objects[PLAYER].hp;
    hud_drain_energy_bar(g, hp > amount ? amount : hp);
}

/* hud_ClearItemBox, EMONKEY 1000:0b74 */
void hud_clear_item_box(struct game *g)
{
    for (int pass = 0; pass < PAGE_COUNT; pass++) {
        flip_draw_page(g);
        render_fill_columns(&g->renderer, PANEL_COL, 16, PANEL_COL + 9, 56, COLOR_BLACK);
    }
}

static int item_col(int col)
{
    return PANEL_COL + 1 + col * 3;
}

static int item_y(int row)
{
    return 18 + row * 19;
}

/* hud_AddItem, EMONKEY 1000:0bb3 */
void hud_add_item(struct game *g, enum item item, int col, int row)
{
    const struct sprite_frame *picture = game_sprite_frame(g, SPRITE_ITEMS, item);

    for (int pass = 0; pass < PAGE_COUNT; pass++) {
        flip_draw_page(g);
        render_image(&g->renderer, item_col(col), item_y(row), &picture->view, DRAW_MASKED);
    }
    g->item_flags[row * 3 + col] = true;
}

/* hud_EraseItemOnPage, EMONKEY 1000:0ccb */
void hud_erase_item_on_page(struct game *g, int col, int row, uint8_t page)
{
    render_set_draw_page(&g->renderer, page);
    render_fill_columns(&g->renderer, item_col(col), item_y(row), item_col(col) + 1, item_y(row) + 15, COLOR_BLACK);
    if (page == 1) {
        g->item_flags[row * 3 + col] = false;
    }
}

enum { LIVES_Y = 156, LIFE_ROWS = 19 };

/* hud_SetLives, EMONKEY 1000:35c3. Shows the spare lives: one less than there are. */
void hud_set_lives(struct game *g, uint8_t lives)
{
    const struct sprite_frame *picture = game_sprite_frame(g, SPRITE_PLAYER, 1);

    for (int pass = 0; pass < PAGE_COUNT; pass++) {
        flip_draw_page(g);
        for (int i = 0; i < lives - 1; i++) {
            render_image(&g->renderer, PANEL_COL + i * 2, LIVES_Y, &picture->view, DRAW_OPAQUE);
        }
    }
    g->lives = lives;
}

/* hud_LoseLife, EMONKEY 1000:6d02 */
void hud_lose_life(struct game *g)
{
    g->lives--;
    if (g->lives == 0) {
        return;
    }

    int col = PANEL_COL + (g->lives - 1) * 2;
    for (int pass = 0; pass < PAGE_COUNT; pass++) {
        flip_draw_page(g);
        render_fill_columns(&g->renderer, col, LIVES_Y, col + 1, LIVES_Y + LIFE_ROWS - 1, COLOR_BLACK);
    }
}
