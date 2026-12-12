/* hud.h: the panel around the playfield: score, lives, energy and the item box. */
#ifndef SUPERKOF_GAME_HUD_H
#define SUPERKOF_GAME_HUD_H

#include "game/game.h"

/* Draws the frame and the empty panel boxes on both pages. */
void hud_draw_screen_layout(struct renderer *r);

/* These draw on both pages and keep the draw page. */
void hud_draw_score(struct game *g);
void hud_refill_energy_bar(struct game *g);
void hud_drain_energy_bar(struct game *g, uint8_t amount);
void hud_clear_item_box(struct game *g);
void hud_add_item(struct game *g, enum item item, int col, int row);
void hud_set_lives(struct game *g, uint8_t lives);
void hud_lose_life(struct game *g);

/* Clears a place on one page, and the item itself with page 1. Leaves that page as the draw page, as the original does:
 * the game's drawing then goes on there. */
void hud_erase_item_on_page(struct game *g, int col, int row, uint8_t page);

/* Takes energy from the player, down to 0. */
void p1_drain_energy(struct game *g, uint8_t amount);

#endif
