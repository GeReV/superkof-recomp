#include "game/scores.h"

#include "tests/c/check.h"

#define SCORE_FILE "test_scores.dat"

static void write_file(const void *data, size_t size)
{
    FILE *file = fopen(SCORE_FILE, "wb");
    CHECK(file != NULL);
    if (file != NULL) {
        CHECK(fwrite(data, 1, size, file) == size);
        fclose(file);
    }
}

static bool is_blank(const struct score_entry *table)
{
    for (int i = 0; i < SCORE_ENTRIES; i++) {
        if (strcmp(table[i].name, "      ") != 0 || table[i].score != 0) {
            return false;
        }
    }
    return true;
}

static void test_score_file_round_trip(void)
{
    struct score_entry table[SCORE_ENTRIES], loaded[SCORE_ENTRIES];
    uint8_t bytes[100];
    for (int i = 0; i < SCORE_ENTRIES; i++) {
        strcpy(table[i].name, "  \x80\x81\x9A ");
        table[i].score = 0x12345 - i;
    }
    CHECK(scores_save(table, SCORE_FILE));

    FILE *file = fopen(SCORE_FILE, "rb");
    CHECK(file != NULL);
    if (file == NULL) {
        return;
    }
    CHECK(fread(bytes, 1, sizeof bytes, file) == 88);
    fclose(file);
    CHECK(memcmp(bytes, "\x06  \x80\x81\x9A \x45\x23\x01\x00\x06", 12) == 0);
    CHECK(memcmp(bytes + 77, "\x06  \x80\x81\x9A \x3E\x23\x01\x00", 11) == 0);

    memset(loaded, 0xAA, sizeof loaded);
    CHECK(scores_load(loaded, SCORE_FILE));
    for (int i = 0; i < SCORE_ENTRIES; i++) {
        CHECK(strcmp(loaded[i].name, table[i].name) == 0 && loaded[i].score == table[i].score);
    }
}

static void test_score_file_damaged(void)
{
    struct score_entry table[SCORE_ENTRIES];
    uint8_t bytes[89];
    memset(bytes, 0xFF, sizeof bytes);

    remove(SCORE_FILE);
    memset(table, 0xAA, sizeof table);
    CHECK(!scores_load(table, SCORE_FILE) && is_blank(table));
    static const size_t wrong_sizes[] = {0, 87, 89};
    for (int i = 0; i < 3; i++) {
        write_file(bytes, wrong_sizes[i]);
        memset(table, 0xAA, sizeof table);
        CHECK(!scores_load(table, SCORE_FILE) && is_blank(table));
    }

    write_file(bytes, 88);
    CHECK(!scores_load(table, SCORE_FILE) && is_blank(table));

    /* The right size, with one bad entry: a score below 0, then a name of 7 letters. */
    memset(bytes, 0, 88);
    bytes[5 * 11 + 10] = 0x80;
    write_file(bytes, 88);
    CHECK(!scores_load(table, SCORE_FILE) && is_blank(table));
    bytes[5 * 11 + 10] = 0;
    bytes[7 * 11] = 7;
    write_file(bytes, 88);
    CHECK(!scores_load(table, SCORE_FILE) && is_blank(table));
    bytes[7 * 11] = 6;
    write_file(bytes, 88);
    CHECK(scores_load(table, SCORE_FILE));
}

static void test_score_file_unwritable(void)
{
    struct score_entry table[SCORE_ENTRIES];
    remove(SCORE_FILE);
    scores_load(table, SCORE_FILE);
    CHECK(!scores_save(table, "no_such_folder/score.dat"));
    CHECK(is_blank(table));
}

static void test_rank(void)
{
    struct score_entry table[SCORE_ENTRIES];
    remove(SCORE_FILE);
    scores_load(table, SCORE_FILE);
    CHECK(scores_rank(table, 0) == NO_RANK && NO_RANK == 9);
    CHECK(scores_rank(table, 1) == 1);
    for (int i = 0; i < SCORE_ENTRIES; i++) {
        table[i].score = 800 - i * 100;
    }
    CHECK(scores_rank(table, 900) == 1 && scores_rank(table, 800) == 2 && scores_rank(table, 700) == 3);
    CHECK(scores_rank(table, 101) == 8 && scores_rank(table, 100) == 9);
}

static void test_hebrew_map(void)
{
    CHECK(scores_latin_to_hebrew('A') == '\x99' && scores_latin_to_hebrew('Z') == '\x86');
    CHECK(scores_latin_to_hebrew('Q') == '/' && scores_latin_to_hebrew('W') == '\'');
    CHECK(scores_latin_to_hebrew(',') == '\x9A' && scores_latin_to_hebrew('.') == '\x95');
    CHECK(scores_latin_to_hebrew('/') == '.' && scores_latin_to_hebrew(';') == '\x93');
    CHECK(scores_latin_to_hebrew('`') == ';' && scores_latin_to_hebrew('5') == '5');
}

int main(void)
{
    test_score_file_round_trip();
    test_score_file_damaged();
    test_score_file_unwritable();
    test_rank();
    test_hebrew_map();
    remove(SCORE_FILE);
    return check_result();
}
