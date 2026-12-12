#include "game/screens.h"

#include <stdio.h>
#include <string.h>

#include "game/level_data.h"
#include "game/sound.h"
#include "game/text.h"
#include "game/wait.h"

enum { SPRITE_MAP_TRAIL = 31, COLOR_PAPER = 10, COLOR_CURSOR = 9, MAX_SHOWN_SCORE = 99999 };

/* vid_ScrollInPlayfield, EMONKEY 1000:087b */
void scr_scroll_in(struct game *g)
{
    for (int step = 0; step < SCROLL_IN_STEPS; step++) {
        render_scroll_in_step(&g->renderer, step);
        wait_ms(g, SCROLL_IN_STEP_MS);
    }
}

/* scr_DrawMapTrail, EMONKEY 1000:2938 */
static void draw_map_trail(struct game *g)
{
    render_set_draw_page(&g->renderer, g->renderer.shown_page);
    for (int level = MAP_TRAIL_FIRST_LEVEL; level <= g->level; level++) {
        const struct map_mark *mark = &map_trail[level - MAP_TRAIL_FIRST_LEVEL];
        const struct sprite_frame *frame = game_sprite_frame(g, SPRITE_MAP_TRAIL, mark->frame);
        render_image(&g->renderer, mark->col, mark->y, &frame->view, DRAW_MASKED);
    }
}

/* scr_ShowPictureWaitKey, EMONKEY 1000:318b */
void scr_show_picture_wait_key(struct game *g, enum picture_id picture, bool show_trail)
{
    render_show_page(&g->renderer, 0);
    render_set_draw_page(&g->renderer, 1);
    render_picture(&g->renderer, &g->assets->pictures[picture]);
    scr_scroll_in(g);
    keys_flush(&g->keys);
    if (show_trail) {
        draw_map_trail(g);
    }
    g->last_key = wait_key(g);
}

/* scr_ShowHelp, EMONKEY 1000:3210 */
void scr_show_help(struct game *g)
{
    scr_show_picture_wait_key(g, PICTURE_HELP, false);
    g->scroll_in_next = true;
    render_set_draw_page(&g->renderer, 0);
}

/* scr_ShowVictory, EMONKEY 1000:3230 */
void scr_show_victory(struct game *g)
{
    sound_play_tune(g, TUNE_VICTORY);
    scr_show_picture_wait_key(g, PICTURE_VICTORY, false);
    g->level = 1;
    render_set_draw_page(&g->renderer, 0);
}

static void clear_to_paper(struct game *g)
{
    render_set_draw_page(&g->renderer, 1);
    render_show_page(&g->renderer, 0);
    render_fill_columns(&g->renderer, 2, 16, 25, 175, COLOR_PAPER);
}

/* hs_ShowTable, EMONKEY 1000:347c */
void hs_show_table(struct game *g, int highlight)
{
    clear_to_paper(g);
    text_draw(g, 0, 0, FONT_TITLE, " \x8D\x89\x80\x89\x99\x84 \x98\x94\x91 "); /* "the record book" */

    for (int i = 0; i < SCORE_ENTRIES; i++) {
        char line[32];
        int32_t score = g->scores[i].score;
        /* Only a damaged file holds a score below 0. */
        if (score < 0) {
            score = 0;
        }
        if (score > MAX_SHOWN_SCORE) {
            score = MAX_SHOWN_SCORE;
        }
        snprintf(line, sizeof line, "%s %05ld", g->scores[i].name, (long)score);
        text_draw(g, 0, i + 2, i + 1 == highlight ? FONT_HIGHLIGHT : FONT_PLAIN, line);
    }
    scr_scroll_in(g);
    g->last_key = wait_key(g);
}

static void draw_name_entry_screen(struct game *g)
{
    char points[32];

    clear_to_paper(g);
    text_draw(g, 3, 1, FONT_PLAIN, "\x9A\x91\x90\x8B\x90");                             /* "you have entered" */
    text_draw(g, 1, 2, FONT_PLAIN, "\x8D\x89\x80\x89\x99\x84 \x98\x94\x91\x8C");         /* "the record book" */
    text_draw(g, 5, 3, FONT_PLAIN, "\x8D\x92");                                         /* "with" */
    snprintf(points, sizeof points, "\x9A\x85\x83\x85\x97\x90 %05ld", (long)g->score); /* "points" */
    points[12] = '\0';                                                                  /* five digits at most */
    text_draw(g, 0, 4, FONT_PLAIN, points);
    text_draw(g, 5, 7, FONT_PLAIN, "\x8A\x8E\x99"); /* "your name" */
    scr_scroll_in(g);
    render_set_draw_page(&g->renderer, 0);
}

/* kbd_ScanToAscii, EMONKEY 1a0e:04d4, with letters in upper case. 0 for keys without a character. */
static char character_of_key(uint8_t scan_code)
{
    static const char characters[LAST_SCAN_CODE + 1] = {
        0,   27,  '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=',  8,   9,   'Q', 'W', 'E', 'R', 'T',
        'Y', 'U', 'I', 'O', 'P', '[', ']', 13,  0,   'A', 'S', 'D', 'F', 'G',  'H', 'J', 'K', 'L', ';', '\'', '`',
        0,   '\\', 'Z', 'X', 'C', 'V', 'B', 'N', 'M', ',', '.', '/', 0,  0,    0,   ' ', 0,   0,   0,   0,   0,
        0,   0,   0,   0,   0,   0,   0,   0,   '7', '8', '9', '-', '4', '5',  '6', '+', '1', '2', '3', '0', '.'};
    return characters[scan_code];
}

/* Hebrew is written from the right: the cursor starts at the last place and moves left. */
static void edit_name(struct game *g, char name[SCORE_NAME_LENGTH + 1])
{
    int place = SCORE_NAME_LENGTH; /* from 1 */

    for (;;) {
        text_draw(g, 3, 8, FONT_HIGHLIGHT, name);
        render_fill_columns(&g->renderer, place * 2 + 6, 157, place * 2 + 7, 159, COLOR_CURSOR);
        g->last_key = wait_key(g);

        if (g->last_key == SCAN_ENTER) {
            return;
        }
        if (g->last_key == SCAN_LEFT && place > 1) {
            place--;
            continue;
        }
        if (g->last_key == SCAN_RIGHT && place < SCORE_NAME_LENGTH) {
            place++;
            continue;
        }
        char letter = scores_latin_to_hebrew(character_of_key(g->last_key));
        if (letter == ' ' || ((uint8_t)letter >= 0x80 && (uint8_t)letter <= 0x9A)) {
            name[place - 1] = letter;
            if (place > 1) {
                place--;
            }
        }
    }
}

/* hs_EnterName, EMONKEY 1000:6fc1 */
void hs_enter_name(struct game *g, int rank)
{
    char name[SCORE_NAME_LENGTH + 1] = "      ";
    struct score_entry *entry = &g->scores[rank - 1];

    sound_play_tune(g, TUNE_HIGH_SCORE);
    memmove(entry + 1, entry, (size_t)(SCORE_ENTRIES - rank) * sizeof *entry);
    entry->score = g->score;
    draw_name_entry_screen(g);
    edit_name(g, name);
    memcpy(entry->name, name, sizeof name);
    scores_save(g->scores, g->score_path); /* like the original, goes on if this fails */
    hs_show_table(g, rank);
}
