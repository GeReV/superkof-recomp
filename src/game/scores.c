#include "game/scores.h"

#include <stdio.h>
#include <string.h>

/* Each entry is a Pascal string[6] (a length byte and six characters) and a 32-bit little-endian score. */
enum { ENTRY_BYTES = 1 + SCORE_NAME_LENGTH + 4, FILE_BYTES = SCORE_ENTRIES * ENTRY_BYTES };

static void clear_table(struct score_entry table[SCORE_ENTRIES])
{
    for (int i = 0; i < SCORE_ENTRIES; i++) {
        memset(table[i].name, ' ', SCORE_NAME_LENGTH);
        table[i].name[SCORE_NAME_LENGTH] = '\0';
        table[i].score = 0;
    }
}

/* Returns false for what the game never writes: a name that is too long, or a score below 0. */
static bool read_entry(struct score_entry *entry, const uint8_t *bytes)
{
    size_t length = bytes[0];
    if (length > SCORE_NAME_LENGTH) {
        return false;
    }
    memcpy(entry->name, bytes + 1, length);
    entry->name[length] = '\0';

    const uint8_t *score = bytes + 1 + SCORE_NAME_LENGTH;
    uint32_t value = score[0] | (uint32_t)score[1] << 8 | (uint32_t)score[2] << 16 | (uint32_t)score[3] << 24;
    entry->score = (int32_t)value;
    return entry->score >= 0;
}

static void write_entry(const struct score_entry *entry, uint8_t *bytes)
{
    size_t length = strlen(entry->name);
    uint32_t value = (uint32_t)entry->score;

    memset(bytes, ' ', 1 + SCORE_NAME_LENGTH);
    bytes[0] = (uint8_t)length;
    memcpy(bytes + 1, entry->name, length);
    for (int i = 0; i < 4; i++) {
        bytes[1 + SCORE_NAME_LENGTH + i] = (uint8_t)(value >> (8 * i));
    }
}

bool scores_load(struct score_entry table[SCORE_ENTRIES], const char *path)
{
    uint8_t bytes[FILE_BYTES + 1]; /* one more, to notice a longer file */

    clear_table(table);
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return false;
    }
    size_t size = fread(bytes, 1, sizeof bytes, file);
    fclose(file);
    if (size != FILE_BYTES) {
        return false;
    }
    for (int i = 0; i < SCORE_ENTRIES; i++) {
        if (!read_entry(&table[i], bytes + i * ENTRY_BYTES)) {
            clear_table(table);
            return false;
        }
    }
    return true;
}

bool scores_save(const struct score_entry table[SCORE_ENTRIES], const char *path)
{
    uint8_t bytes[FILE_BYTES];
    for (int i = 0; i < SCORE_ENTRIES; i++) {
        write_entry(&table[i], bytes + i * ENTRY_BYTES);
    }

    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        return false;
    }
    bool written = fwrite(bytes, 1, sizeof bytes, file) == sizeof bytes;
    return fclose(file) == 0 && written;
}

int scores_rank(const struct score_entry table[SCORE_ENTRIES], int32_t score)
{
    int rank = NO_RANK;
    while (rank > 1 && table[rank - 2].score < score) {
        rank--;
    }
    return rank;
}

/* hs_LatinToHebrew, EMONKEY 1000:6f00: the letters of the standard Israeli keyboard, in code page 862. */
char scores_latin_to_hebrew(char c)
{
    static const char letters[] = "\x99\x90\x81\x82\x97\x8B\x92\x89\x8F\x87\x8C\x8A\x96"
                                  "\x8E\x8D\x94/\x98\x83\x80\x85\x84'\x91\x88\x86";
    if (c >= 'A' && c <= 'Z') {
        return letters[c - 'A'];
    }
    switch (c) {
    case ',':
        return '\x9A';
    case '.':
        return '\x95';
    case '/':
        return '.';
    case ';':
        return '\x93';
    case '`':
        return ';';
    default:
        return c;
    }
}
