#include "extract/write.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host/files.h"
#include "third_party/cjson/cJSON.h"
#include "third_party/stb/stb_image_write.h"

/* Where things are in MONKEY.RSC, as the former tools/extract_assets had them. */
enum {
    DIGITS_AT = 0x1B,
    PROJECTILES_AT = 0x51B,
    SPRITES_AT = 0x6C3,
    STORED_SPRITES = 33,
    RECOLOURED_SPRITE_COUNT = 11,
    SPRITE_COUNT = STORED_SPRITES + RECOLOURED_SPRITE_COUNT,
    PROJECTILE_COUNT = 6,
    DIGIT_COUNT = 10,
    TILE_SET_COUNT = 6,
    LOBBY_SET = 3,
    LOBBY_COPY_COUNT = 0x1C,
    MAX_TILES = 256,
    MAX_TILE_FRAMES = 4,
    TILE_BYTES = 128, /* 2 bytes x 16 rows x 4 planes */
    TILE_SIZE = 16,
    TILE_SHEET_WIDTH = TILE_SIZE * MAX_TILE_FRAMES,
    PICTURES_AT = 0x1A630,
    PICTURE_SIZE = 0x3C00,
    PICTURE_COUNT = 4,
    LEVEL_COUNT = 20,
    LEVEL_ROWS = 10,
    MAX_PATH_LENGTH = 512
};

/* clang-format off */
static const size_t tile_sets_at[TILE_SET_COUNT + 1] = {0x108E4, 0x12CC3, 0x14D1C, 0x15CC3, 0x16B7E, 0x188C9,
                                                        PICTURES_AT};
static const char *const picture_names[PICTURE_COUNT] = {"help", "map", "title", "victory"};
static const size_t levels_at[LEVEL_COUNT] = {0x29630, 0x29858, 0x29B34, 0x2A09A, 0x2A81C, 0x2AC92, 0x2B2E8,
                                              0x2B93E, 0x2B9F4, 0x2BE74, 0x2C416, 0x2C9AE, 0x2CAAA, 0x2D254,
                                              0x2D9D6, 0x2DFE6, 0x2E100, 0x2E620, 0x2EC44, 0x2EF02};

/* Sprites 33..43: a stored sprite with planes swapped, as the original builds them at run time. */
static const struct {
    int source;
    uint8_t select[4];
} recoloured_sprites[RECOLOURED_SPRITE_COUNT] = {
    {7, {1, 1, 3, 4}},  {9, {2, 1, 3, 4}},    {10, {0, 2, 3, 4}}, {11, {0, 2, 3, 4}}, {24, {2, 1, 3, 4}},
    {7, {1, 3, 2, 2}},  {32, {1, 2, 3, 2}},   {17, {255, 2, 3, 4}}, {1, {1, 2, 3, 2}}, {3, {2, 1, 3, 4}},
    {3, {1, 2, 1, 4}}};

/* The lobby's tile set gets two recoloured copies of its tiles 1..0x1C, at 0x1D and 0x39. */
static const struct {
    int first;
    uint8_t select[4];
} lobby_copies[2] = {{0x1D, {3, 2, 1, 4}}, {0x39, {1, 2, 1, 4}}};

/* clang-format on */

typedef struct frames {
    int count;
    planar_image_t *images;
} frames_t;

typedef struct tile {
    int attribute;
    int frame_count;
    planar_image_t frames[MAX_TILE_FRAMES];
} tile_t;

typedef struct writer {
    rsc_t *rsc;
    const char *root;
} writer_t;

static bool join(writer_t *w, char *path, const char *file)
{
    int length = snprintf(path, MAX_PATH_LENGTH, "%s/%s", w->root, file);

    if (length < 0 || length >= MAX_PATH_LENGTH) {
        rsc_fail(w->rsc, "%s/%s: the path is too long", w->root, file);
        return false;
    }
    return true;
}

static bool make_folder(writer_t *w, const char *name)
{
    char path[MAX_PATH_LENGTH];

    if (!join(w, path, name)) {
        return false;
    }
    if (!files_make_directory(path)) {
        rsc_fail(w->rsc, "cannot write %s", path);
        return false;
    }
    return true;
}

static bool write_png(writer_t *w, const char *file, int width, int height, const uint8_t *rgba)
{
    char path[MAX_PATH_LENGTH];

    if (!join(w, path, file)) {
        return false;
    }
    if (!stbi_write_png(path, width, height, 4, rgba, (ptrdiff_t)width * 4)) {
        rsc_fail(w->rsc, "cannot write %s", path);
        return false;
    }
    return true;
}

static uint8_t *new_sheet(writer_t *w, int width, int height)
{
    if (width <= 0 || height <= 0) {
        rsc_fail(w->rsc, "an image of %d x %d pixels is empty", width, height);
        return NULL;
    }

    uint8_t *sheet = calloc((size_t)width * (size_t)height, 4);

    if (sheet == NULL) {
        rsc_fail(w->rsc, "not enough memory for a %d x %d image", width, height);
    }
    return sheet;
}

static cJSON *add_object(cJSON *array)
{
    cJSON *object = cJSON_CreateObject();

    cJSON_AddItemToArray(array, object);
    return object;
}

/* write_strip of the former tools/extract_assets: images left to right in one sheet. Returns its manifest entry. */
static cJSON *write_strip(writer_t *w, const char *file, const planar_image_t *images, int count)
{
    int width = 0, height = 0;

    for (int i = 0; i < count; i++) {
        width += images[i].width_bytes * 8;
        height = images[i].rows > height ? images[i].rows : height;
    }
    uint8_t *sheet = new_sheet(w, width, height);
    if (sheet == NULL) {
        return NULL;
    }
    cJSON *entry = cJSON_CreateObject();
    cJSON_AddStringToObject(entry, "file", file);
    cJSON *frames = cJSON_AddArrayToObject(entry, "frames");
    int x = 0;
    for (int i = 0; i < count; i++) {
        planar_to_rgba(&images[i], sheet, (size_t)width * 4, x);
        cJSON *frame = add_object(frames);
        cJSON_AddNumberToObject(frame, "x", x);
        cJSON_AddNumberToObject(frame, "y", 0);
        cJSON_AddNumberToObject(frame, "w", images[i].width_bytes * 8);
        cJSON_AddNumberToObject(frame, "h", images[i].rows);
        cJSON_AddNumberToObject(frame, "dx", 0);
        cJSON_AddNumberToObject(frame, "dy", 0);
        cJSON_AddNumberToObject(frame, "cols", images[i].width_bytes);
        cJSON_AddNumberToObject(frame, "rows", images[i].rows);
        x += images[i].width_bytes * 8;
    }
    bool written = write_png(w, file, width, height, sheet);
    free(sheet);
    if (!written) {
        cJSON_Delete(entry);
        return NULL;
    }
    return entry;
}

/* read_sprites of the former tools/extract_assets: the projectiles, then the stored sprites and their recoloured
 * copies. */
static bool read_sprites(rsc_t *rsc, planar_image_t projectiles[PROJECTILE_COUNT], frames_t sprites[SPRITE_COUNT])
{
    char what[64];
    size_t at = PROJECTILES_AT;

    for (int k = 0; k < PROJECTILE_COUNT; k++) {
        snprintf(what, sizeof what, "projectile %d", k);
        if (!rsc_masked(rsc, at, what, &projectiles[k], &at)) {
            return false;
        }
    }
    if (!rsc_check_end(rsc, "projectiles", at, SPRITES_AT)) {
        return false;
    }
    for (int number = 0; number < STORED_SPRITES; number++) {
        snprintf(what, sizeof what, "sprite %d", number);
        const uint8_t *count = rsc_take(rsc, at, 1, what);
        if (count == NULL) {
            return false;
        }
        at++;
        sprites[number].count = *count;
        sprites[number].images = calloc(*count > 0 ? *count : 1, sizeof(planar_image_t));
        if (sprites[number].images == NULL) {
            rsc_fail(rsc, "not enough memory for %s", what);
            return false;
        }
        for (int k = 0; k < *count; k++) {
            snprintf(what, sizeof what, "sprite %d frame %d", number, k);
            if (!rsc_masked(rsc, at, what, &sprites[number].images[k], &at)) {
                return false;
            }
        }
    }
    if (!rsc_check_end(rsc, "sprites", at, tile_sets_at[0])) {
        return false;
    }
    for (int i = 0; i < RECOLOURED_SPRITE_COUNT; i++) {
        const frames_t *source = &sprites[recoloured_sprites[i].source];
        frames_t *copy = &sprites[STORED_SPRITES + i];
        copy->count = source->count;
        copy->images = calloc(source->count > 0 ? (size_t)source->count : 1, sizeof(planar_image_t));
        if (copy->images == NULL) {
            rsc_fail(rsc, "not enough memory for sprite %d", STORED_SPRITES + i);
            return false;
        }
        for (int k = 0; k < source->count; k++) {
            copy->images[k] = planar_recoloured(&source->images[k], recoloured_sprites[i].select);
        }
    }
    return true;
}

/* read_tile_set of the former tools/extract_assets: tiles and their attributes, with the lobby's recoloured copies
 * appended. */
static int read_tile_set(rsc_t *rsc, int index, tile_t *tiles)
{
    char what[32];
    size_t at = tile_sets_at[index];

    snprintf(what, sizeof what, "tile set %d", index + 1);
    const uint8_t *count = rsc_take(rsc, at, 1, what);
    if (count == NULL) {
        return -1;
    }
    at++;
    for (int number = 0; number < *count; number++) {
        const uint8_t *frame_count = rsc_take(rsc, at, 1, what);
        if (frame_count == NULL) {
            return -1;
        }
        if (*frame_count < 1 || *frame_count > MAX_TILE_FRAMES) {
            rsc_fail(rsc, "%s tile %d: %d frames", what, number, *frame_count);
            return -1;
        }
        tiles[number].frame_count = *frame_count;
        for (int k = 0; k < *frame_count; k++) {
            if (!rsc_planar(rsc, at + 1 + TILE_BYTES * (size_t)k, 2, TILE_SIZE, what, &tiles[number].frames[k])) {
                return -1;
            }
        }
        const uint8_t *attribute = rsc_take(rsc, at + 1 + TILE_BYTES * (size_t)*frame_count, 1, what);
        if (attribute == NULL) {
            return -1;
        }
        tiles[number].attribute = *attribute;
        at += 2 + TILE_BYTES * (size_t)*frame_count;
    }
    if (!rsc_check_end(rsc, what, at, tile_sets_at[index + 1])) {
        return -1;
    }
    int total = *count;
    if (index != LOBBY_SET) {
        return total;
    }
    for (int c = 0; c < 2; c++) {
        char tiles_what[48];
        snprintf(tiles_what, sizeof tiles_what, "%s tiles", what);
        if (!rsc_check_end(rsc, tiles_what, (size_t)total, (size_t)lobby_copies[c].first)) {
            return -1;
        }
        for (int t = 1; t <= LOBBY_COPY_COUNT; t++) {
            tile_t *copy = &tiles[total++];
            *copy = tiles[t];
            for (int k = 0; k < copy->frame_count; k++) {
                copy->frames[k] = planar_recoloured(&tiles[t].frames[k], lobby_copies[c].select);
            }
        }
    }
    return total;
}

/* write_tile_set of the former tools/extract_assets: one tile per 16-pixel row of the sheet, its frames left to
 * right. */
static cJSON *write_tile_set(writer_t *w, int index)
{
    static tile_t tiles[MAX_TILES];
    char file[32];

    int count = read_tile_set(w->rsc, index, tiles);
    if (count < 0) {
        return NULL;
    }
    snprintf(file, sizeof file, "tiles/set%d.png", index + 1);
    uint8_t *sheet = new_sheet(w, TILE_SHEET_WIDTH, TILE_SIZE * count);
    if (sheet == NULL) {
        return NULL;
    }
    cJSON *entry = cJSON_CreateObject();
    cJSON_AddStringToObject(entry, "file", file);
    cJSON *entries = cJSON_AddArrayToObject(entry, "tiles");
    size_t stride = (size_t)TILE_SHEET_WIDTH * 4;
    for (int number = 0; number < count; number++) {
        cJSON *tile = add_object(entries);
        cJSON_AddNumberToObject(tile, "attribute", tiles[number].attribute);
        cJSON *frames = cJSON_AddArrayToObject(tile, "frames");
        for (int k = 0; k < tiles[number].frame_count; k++) {
            planar_to_rgba(&tiles[number].frames[k], sheet + stride * TILE_SIZE * (size_t)number, stride,
                           TILE_SIZE * k);
            cJSON *frame = add_object(frames);
            cJSON_AddNumberToObject(frame, "x", TILE_SIZE * k);
            cJSON_AddNumberToObject(frame, "y", TILE_SIZE * number);
        }
    }
    bool written = write_png(w, file, TILE_SHEET_WIDTH, TILE_SIZE * count, sheet);
    free(sheet);
    if (!written) {
        cJSON_Delete(entry);
        return NULL;
    }
    return entry;
}

static bool write_picture(writer_t *w, int k, cJSON *pictures)
{
    enum {
        WIDTH_BYTES = 24,
        ROWS = 160,
        WIDTH = WIDTH_BYTES * 8
    };

    planar_image_t image;
    char file[32];

    if (!rsc_planar(w->rsc, PICTURES_AT + PICTURE_SIZE * (size_t)k, WIDTH_BYTES, ROWS, picture_names[k], &image)) {
        return false;
    }
    uint8_t *sheet = new_sheet(w, WIDTH, ROWS);
    if (sheet == NULL) {
        return false;
    }
    planar_to_rgba(&image, sheet, (size_t)WIDTH * 4, 0);
    snprintf(file, sizeof file, "pics/%s.png", picture_names[k]);
    bool written = write_png(w, file, WIDTH, ROWS, sheet);
    free(sheet);
    cJSON_AddStringToObject(pictures, picture_names[k], file);
    return written;
}

/* read_level of the former tools/extract_assets, written as 10 rows of two-digit hex tile numbers. */
static bool write_level(writer_t *w, int index, cJSON *levels)
{
    char what[32], file[32], path[MAX_PATH_LENGTH];
    size_t at = levels_at[index];

    snprintf(what, sizeof what, "level %d", index + 1);
    const uint8_t *header = rsc_take(w->rsc, at, 2, what);
    if (header == NULL) {
        return false;
    }
    size_t cols = (size_t)(header[0] | header[1] << 8);
    const uint8_t *cells = rsc_take(w->rsc, at + 2, LEVEL_ROWS * cols, what);
    size_t next = index + 1 < LEVEL_COUNT ? levels_at[index + 1] : w->rsc->size;
    if (cells == NULL || !rsc_check_end(w->rsc, what, at + 2 + LEVEL_ROWS * cols, next)) {
        return false;
    }
    snprintf(file, sizeof file, "levels/lev%02d.txt", index + 1);
    cJSON_AddItemToArray(levels, cJSON_CreateString(file));
    if (!join(w, path, file)) {
        return false;
    }
    FILE *out = fopen(path, "wb");
    if (out == NULL) {
        rsc_fail(w->rsc, "cannot write %s", path);
        return false;
    }
    for (int row = 0; row < LEVEL_ROWS; row++) {
        for (size_t col = 0; col < cols; col++) {
            fprintf(out, col == 0 ? "%02x" : " %02x", cells[LEVEL_ROWS * col + (size_t)row]);
        }
        fputc('\n', out);
    }
    if (fclose(out) != 0) {
        rsc_fail(w->rsc, "cannot write %s", path);
        return false;
    }
    return true;
}

static bool write_manifest(writer_t *w, cJSON *manifest)
{
    char path[MAX_PATH_LENGTH];
    char *text = cJSON_Print(manifest);

    if (text == NULL) {
        rsc_fail(w->rsc, "not enough memory for the manifest");
        return false;
    }
    if (!join(w, path, "manifest.jsn")) {
        free(text);
        return false;
    }
    FILE *out = fopen(path, "wb");
    bool written = out != NULL && fputs(text, out) >= 0 && fputc('\n', out) != EOF;
    if (out != NULL && fclose(out) != 0) {
        written = false;
    }
    free(text);
    if (!written) {
        rsc_fail(w->rsc, "cannot write %s", path);
    }
    return written;
}

static bool write_sprites(writer_t *w, cJSON *manifest)
{
    planar_image_t projectiles[PROJECTILE_COUNT];
    planar_image_t digits[DIGIT_COUNT];
    frames_t sprites[SPRITE_COUNT];
    bool ok = true;

    memset(sprites, 0, sizeof sprites);
    if (!read_sprites(w->rsc, projectiles, sprites)) {
        ok = false;
    }
    cJSON *list = cJSON_AddArrayToObject(manifest, "sprites");
    for (int n = 0; ok && n < SPRITE_COUNT; n++) {
        char file[32];
        snprintf(file, sizeof file, "sprites/spr%02d.png", n);
        cJSON *entry = write_strip(w, file, sprites[n].images, sprites[n].count);
        ok = entry != NULL;
        cJSON_AddItemToArray(list, entry);
    }
    for (int n = 0; n < SPRITE_COUNT; n++) {
        free(sprites[n].images);
    }
    if (!ok) {
        return false;
    }
    cJSON *entry = write_strip(w, "proj.png", projectiles, PROJECTILE_COUNT);
    if (entry == NULL) {
        return false;
    }
    cJSON_AddItemToObject(manifest, "projectiles", entry);
    for (int k = 0; k < DIGIT_COUNT; k++) {
        char what[16];
        snprintf(what, sizeof what, "digit %d", k);
        if (!rsc_planar(w->rsc, DIGITS_AT + TILE_BYTES * (size_t)k, 2, TILE_SIZE, what, &digits[k])) {
            return false;
        }
    }
    entry = write_strip(w, "digits.png", digits, DIGIT_COUNT);
    if (entry == NULL) {
        return false;
    }
    cJSON_AddItemToObject(manifest, "digits", entry);
    return true;
}

/* write_assets of the former tools/extract_assets. */
static bool write_all(writer_t *w, cJSON *manifest)
{
    static const char *const folders[] = {"sprites", "tiles", "pics", "levels"};

    for (size_t i = 0; i < sizeof folders / sizeof folders[0]; i++) {
        if (!make_folder(w, folders[i])) {
            return false;
        }
    }
    cJSON_AddNumberToObject(manifest, "version", 1);
    if (!write_sprites(w, manifest)) {
        return false;
    }
    cJSON *tile_sets = cJSON_AddArrayToObject(manifest, "tile_sets");
    for (int n = 0; n < TILE_SET_COUNT; n++) {
        cJSON *entry = write_tile_set(w, n);
        if (entry == NULL) {
            return false;
        }
        cJSON_AddItemToArray(tile_sets, entry);
    }
    cJSON *pictures = cJSON_AddObjectToObject(manifest, "pictures");
    for (int k = 0; k < PICTURE_COUNT; k++) {
        if (!write_picture(w, k, pictures)) {
            return false;
        }
    }
    cJSON *levels = cJSON_AddArrayToObject(manifest, "levels");
    for (int n = 0; n < LEVEL_COUNT; n++) {
        if (!write_level(w, n, levels)) {
            return false;
        }
    }
    return write_manifest(w, manifest);
}

bool write_assets(rsc_t *rsc, const char *root)
{
    writer_t w;
    w.rsc = rsc;
    w.root = root;
    cJSON *manifest = cJSON_CreateObject();

    /* Rows unfiltered: faster on a 386 than trying every filter on every row, and readable by tests/tools/png_read. */
    stbi_write_force_png_filter = 0;
    stbi_write_png_compression_level = 1;

    if (manifest == NULL) {
        rsc_fail(rsc, "not enough memory for the manifest");
        return false;
    }
    bool ok = write_all(&w, manifest);
    cJSON_Delete(manifest);
    return ok;
}
