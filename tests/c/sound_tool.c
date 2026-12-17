/* sound_tool: write the game's sounds as WAV files, to hear them without playing, or print the notes.
 *
 *   sound_tool DIR [STEP_CLOCKS]    title.wav, scores.wav and victory.wav, one round each, and the same without
 *                                   clicks as title2.wav and so on; one file for each effect;
 *                                   effects.wav with all of them, half a second apart. STEP_CLOCKS: src/game/tunes.h.
 *   sound_tool --notes              "TUNE NOTE TICKS DIVISOR" for each note
 *
 * The files are the original's music: never put them into git. Exit: 0 done, 1 cannot write, 2 usage. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/tunes.h"
#include "host/speaker.h"

enum {
    RATE = 48000,
    HEADER_SIZE = 44,
    PAUSE_MS = 500,
    MAX_STEP_CLOCKS = 10000
};

static const char *const tune_names[TUNE_COUNT] = {"title", "scores", "victory"};
static const char *const effect_names[] = {"shot", "land", "hit", "stomp", "dying", "locked", "life"};

enum {
    EFFECT_COUNT = sizeof effect_names / sizeof effect_names[0]
};

static void put(FILE *file, uint32_t value, int bytes)
{
    for (int i = 0; i < bytes; i++) {
        putc((int)(value >> (8 * i) & 0xFF), file);
    }
}

static void write_header(FILE *file, uint32_t data_size)
{
    fputs("RIFF", file);
    put(file, HEADER_SIZE - 8 + data_size, 4);
    fputs("WAVEfmt ", file);
    put(file, 16, 4);
    put(file, 1, 2); /* plain samples */
    put(file, 1, 2); /* mono */
    put(file, RATE, 4);
    put(file, RATE * 2, 4);
    put(file, 2, 2);
    put(file, 16, 2);
    fputs("data", file);
    put(file, data_size, 4);
}

static FILE *open_wave(const char *directory, const char *name)
{
    char path[1000];

    snprintf(path, sizeof path, "%s/%s.wav", directory, name);
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        fprintf(stderr, "sound_tool: cannot write %s\n", path);
        exit(1);
    }
    write_header(file, 0);
    return file;
}

static void write_sound(FILE *file, const host_tone_t *tones, int count, uint32_t ms, bool soft)
{
    static speaker_t speaker;
    uint32_t left = ms * (RATE / 1000);

    speaker_set_soft(&speaker, soft);
    speaker_play(&speaker, tones, count, false);
    while (left > 0) {
        int16_t samples[512];
        int part = left < 512 ? (int)left : 512;
        speaker_render(&speaker, samples, part, RATE);
        for (int i = 0; i < part; i++) {
            put(file, (uint16_t)samples[i], 2);
        }
        left -= (uint32_t)part;
    }
}

static void close_wave(FILE *file)
{
    long size = ftell(file);
    bool sought = size >= HEADER_SIZE && fseek(file, 0, SEEK_SET) == 0;

    if (sought) {
        write_header(file, (uint32_t)size - HEADER_SIZE);
    }

    if (!sought || ferror(file) || fclose(file) != 0) {
        fprintf(stderr, "sound_tool: cannot write\n");
        exit(1);
    }
}

static void write_waves(const char *directory, unsigned step_clocks)
{
    host_tone_t tones[HOST_MAX_TONES];

    for (int i = 0; i < TUNE_COUNT * 2; i++) {
        bool soft = i >= TUNE_COUNT;
        char name[20];
        snprintf(name, sizeof name, "%s%s", tune_names[i % TUNE_COUNT], soft ? "2" : "");
        FILE *file = open_wave(directory, name);
        int count = tune_tones((tune_t)(i % TUNE_COUNT), tones);
        write_sound(file, tones, count, tones_length_ms(tones, count), soft);
        close_wave(file);
    }
    FILE *all = open_wave(directory, "effects");
    for (int i = 0; i < EFFECT_COUNT; i++) {
        FILE *file = open_wave(directory, effect_names[i]);
        int count = effect_tones((sound_effect_t)i, step_clocks, tones);
        uint32_t length = tones_length_ms(tones, count);
        write_sound(file, tones, count, length, false);
        close_wave(file);
        write_sound(all, tones, count, length + PAUSE_MS, false);
    }
    close_wave(all);
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--notes") == 0) {
        for (int tune = 0; tune < TUNE_COUNT; tune++) {
            for (int i = 0; i < tune_note_count((tune_t)tune); i++) {
                const tune_note_t *note = &tune_notes((tune_t)tune)[i];
                printf("%s %d %d %d\n", tune_names[tune], i, note->ticks, note->divisor);
            }
        }
        return 0;
    }
    long step_clocks = argc == 3 ? strtol(argv[2], NULL, 10) : SWEEP_STEP_CLOCKS;
    if (argc < 2 || argc > 3 || argv[1][0] == '-' || step_clocks < 1 || step_clocks > MAX_STEP_CLOCKS) {
        fprintf(stderr, "usage: sound_tool DIR [STEP_CLOCKS]\n       sound_tool --notes\n");
        return 2;
    }
    write_waves(argv[1], (unsigned)step_clocks);
    return 0;
}
