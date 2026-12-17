/* scores.h: the high score table and its file, score.dat. */
#ifndef SUPERKOF_GAME_SCORES_H
#define SUPERKOF_GAME_SCORES_H

#include <stdbool.h>
#include <stdint.h>

enum {
    SCORE_ENTRIES = 8,
    SCORE_NAME_LENGTH = 6,
    NO_RANK = SCORE_ENTRIES + 1
};

typedef struct score_entry {
    char name[SCORE_NAME_LENGTH + 1]; /* code page 862 */
    int32_t score;
} score_entry_t;

/* Returns false and gives a blank table if the file is missing or has the wrong size. */
bool scores_load(score_entry_t table[SCORE_ENTRIES], const char *path);
bool scores_save(const score_entry_t table[SCORE_ENTRIES], const char *path);

/* The place a score would take, from 1, or NO_RANK. */
int scores_rank(const score_entry_t table[SCORE_ENTRIES], int32_t score);

/* The Hebrew letter on the same key as an upper-case Latin letter or a sign. */
char scores_latin_to_hebrew(char c);

#endif
