#include "render/assets.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "third_party/cjson/cJSON.h"

#define MANIFEST_NAME "manifest.jsn"

enum {
    MANIFEST_VERSION = 1,
    MAX_PATH_TEXT = 512,
    MAX_FIELD_TEXT = 80,
    MAX_COORDINATE = 16384,
    MAX_DRAW_OFFSET = 320
};

typedef struct loader {
    assets_t *assets;
    const char *directory;
    char *error;
    size_t error_size;
} loader_t;

/* ---- errors, paths and files ---- */

/* Records the problem and returns false, so callers can write "return fail(...)". */
static bool fail(loader_t *loader, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(loader->error, loader->error_size, format, args);
    va_end(args);
    return false;
}

static bool fail_field(loader_t *loader, const char *field, const char *problem)
{
    return fail(loader, "%s/%s: %s %s", loader->directory, MANIFEST_NAME, field, problem);
}

static bool make_path(loader_t *loader, char path[MAX_PATH_TEXT], const char *file)
{
    int length = snprintf(path, MAX_PATH_TEXT, "%s/%s", loader->directory, file);
    if (length < 0 || length >= MAX_PATH_TEXT) {
        return fail(loader, "%s: the path is too long", file);
    }
    return true;
}

/* Reads a whole file as zero-terminated text. Returns NULL if it cannot. */
static char *read_text(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return NULL;
    }

    char *text = NULL;
    size_t size = 0, capacity = 0;
    for (;;) {
        if (capacity - size < 2) {
            capacity = capacity == 0 ? 4096 : capacity * 2;
            char *grown = realloc(text, capacity);
            if (grown == NULL) {
                break;
            }
            text = grown;
        }
        size_t got = fread(text + size, 1, capacity - size - 1, file);
        size += got;
        if (got == 0) {
            bool complete = !ferror(file);
            fclose(file);
            if (!complete) {
                free(text);
                return NULL;
            }
            text[size] = '\0';
            return text;
        }
    }
    fclose(file);
    free(text);
    return NULL;
}

static bool load_image(loader_t *loader, const char *file, const image_t **result)
{
    assets_t *assets = loader->assets;
    image_t *image = &assets->images[assets->image_count];
    char path[MAX_PATH_TEXT];
    if (!make_path(loader, path, file) ||
        !image_load(image, path, &assets->palette, loader->error, loader->error_size)) {
        return false;
    }
    assets->image_count++;
    *result = image;
    return true;
}

/* ---- manifest fields: "field" is the full name for messages, such as sprites[0].frames[0].w ---- */

static bool
get_int(loader_t *loader, const cJSON *object, const char *parent, const char *name, int min, int max, int *value)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    char field[MAX_FIELD_TEXT], problem[MAX_FIELD_TEXT];
    if (cJSON_IsNumber(item) && item->valuedouble >= min && item->valuedouble <= max &&
        item->valuedouble == (double)(int)item->valuedouble) {
        *value = (int)item->valuedouble;
        return true;
    }
    snprintf(field, sizeof field, "%s%s%s", parent, parent[0] != '\0' ? "." : "", name);
    snprintf(problem, sizeof problem, "must be a whole number from %d to %d", min, max);
    return fail_field(loader, field, problem);
}

/* The file name in item, or NULL after recording the problem. */
static const char *get_file_name(loader_t *loader, const cJSON *item, const char *field)
{
    if (!cJSON_IsString(item) || item->valuestring[0] == '\0') {
        fail_field(loader, field, "must be a file name in quotes");
        return NULL;
    }
    return item->valuestring;
}

/* The file name in an object's "file" field, or NULL after recording the problem. */
static const char *get_sheet_name(loader_t *loader, const cJSON *object, const char *parent)
{
    char field[MAX_FIELD_TEXT];
    snprintf(field, sizeof field, "%s.file", parent);
    return get_file_name(loader, cJSON_GetObjectItemCaseSensitive(object, "file"), field);
}

static bool get_list(loader_t *loader,
                     const cJSON *object,
                     const char *parent,
                     const char *name,
                     int min,
                     int max,
                     const cJSON **list,
                     int *count)
{
    char field[MAX_FIELD_TEXT], problem[MAX_FIELD_TEXT];
    snprintf(field, sizeof field, "%s%s%s", parent, parent[0] != '\0' ? "." : "", name);
    *list = cJSON_GetObjectItemCaseSensitive(object, name);
    if (!cJSON_IsArray(*list)) {
        return fail_field(loader, field, "is missing or not a list");
    }
    *count = cJSON_GetArraySize(*list);
    if (*count >= min && *count <= max) {
        return true;
    }
    if (min == max) {
        snprintf(problem, sizeof problem, "must have %d entries, not %d", max, *count);
    } else {
        snprintf(problem, sizeof problem, "must have %d to %d entries, not %d", min, max, *count);
    }
    return fail_field(loader, field, problem);
}

/* ---- images ---- */

static bool make_view(const image_t *sheet, int x, int y, int width, int height, image_view_t *view)
{
    if (width > sheet->width - x || height > sheet->height - y) {
        return false;
    }
    view->pixels = sheet->pixels + (size_t)y * (size_t)sheet->width + (size_t)x;
    view->stride = sheet->width;
    view->width = width;
    view->height = height;
    return true;
}

static bool load_frame(loader_t *loader,
                       const cJSON *json,
                       const char *field,
                       const char *file,
                       int index,
                       const image_t *sheet,
                       sprite_frame_t *frame)
{
    int x = 0, y = 0, width = 0, height = 0, dx = 0, dy = 0, cols = 0, rows = 0;

    if (!get_int(loader, json, field, "x", 0, MAX_COORDINATE, &x) ||
        !get_int(loader, json, field, "y", 0, MAX_COORDINATE, &y) ||
        !get_int(loader, json, field, "w", 1, MAX_COORDINATE, &width) ||
        !get_int(loader, json, field, "h", 1, MAX_COORDINATE, &height) ||
        !get_int(loader, json, field, "dx", -MAX_DRAW_OFFSET, MAX_DRAW_OFFSET, &dx) ||
        !get_int(loader, json, field, "dy", -MAX_DRAW_OFFSET, MAX_DRAW_OFFSET, &dy) ||
        !get_int(loader, json, field, "cols", 1, 40, &cols) || !get_int(loader, json, field, "rows", 1, 200, &rows)) {
        return false;
    }
    if (!make_view(sheet, x, y, width, height, &frame->view)) {
        return fail(loader, "%s/%s: frame %d (%dx%d at %d,%d) is outside the %dx%d image", loader->directory, file,
                    index, width, height, x, y, sheet->width, sheet->height);
    }
    frame->draw_dx = (int16_t)dx;
    frame->draw_dy = (int16_t)dy;
    frame->cols = (int16_t)cols;
    frame->rows = (int16_t)rows;
    return true;
}

/* A {file, frames} entry. "parent" is its name in messages. */
static bool load_frames(loader_t *loader,
                        const cJSON *json,
                        const char *parent,
                        int min,
                        int max,
                        sprite_frame_t *frames,
                        int *count)
{
    const char *file = get_sheet_name(loader, json, parent);
    const cJSON *list, *item;
    const image_t *sheet;
    if (file == NULL || !get_list(loader, json, parent, "frames", min, max, &list, count) ||
        !load_image(loader, file, &sheet)) {
        return false;
    }

    int index = 0;
    cJSON_ArrayForEach (item, list) {
        char field[MAX_FIELD_TEXT];
        snprintf(field, sizeof field, "%s.frames[%d]", parent, index);
        if (!load_frame(loader, item, field, file, index, sheet, &frames[index])) {
            return false;
        }
        index++;
    }
    return true;
}

static bool load_sprites(loader_t *loader, const cJSON *root)
{
    const cJSON *list, *item;
    int count, index = 0;
    if (!get_list(loader, root, "", "sprites", SPRITE_COUNT, SPRITE_COUNT, &list, &count)) {
        return false;
    }
    cJSON_ArrayForEach (item, list) {
        char field[MAX_FIELD_TEXT];
        sprite_t *sprite = &loader->assets->sprites[index];
        snprintf(field, sizeof field, "sprites[%d]", index);
        if (!load_frames(loader, item, field, 1, MAX_SPRITE_FRAMES, sprite->frames, &sprite->frame_count)) {
            return false;
        }
        index++;
    }
    return true;
}

static bool load_tile(loader_t *loader,
                      const cJSON *json,
                      const char *parent,
                      const char *file,
                      int index,
                      const image_t *sheet,
                      tile_t *tile)
{
    char field[MAX_FIELD_TEXT];
    const cJSON *list, *item;
    int attribute = 0, count = 0, frame = 0;
    snprintf(field, sizeof field, "%s.tiles[%d]", parent, index);
    if (!get_int(loader, json, field, "attribute", 0, 255, &attribute) ||
        !get_list(loader, json, field, "frames", 1, MAX_TILE_FRAMES, &list, &count)) {
        return false;
    }
    tile->attribute = (uint8_t)attribute;
    tile->frame_count = (uint8_t)count;

    cJSON_ArrayForEach (item, list) {
        int x = 0, y = 0;
        snprintf(field, sizeof field, "%s.tiles[%d].frames[%d]", parent, index, frame);
        if (!get_int(loader, item, field, "x", 0, MAX_COORDINATE, &x) ||
            !get_int(loader, item, field, "y", 0, MAX_COORDINATE, &y)) {
            return false;
        }
        if (!make_view(sheet, x, y, TILE_SIZE, TILE_SIZE, &tile->frames[frame])) {
            return fail(loader, "%s/%s: tile %d frame %d (at %d,%d) is outside the %dx%d image", loader->directory,
                        file, index, frame, x, y, sheet->width, sheet->height);
        }
        frame++;
    }
    return true;
}

static bool load_tile_sets(loader_t *loader, const cJSON *root)
{
    const cJSON *sets, *set_json;
    int set_count, set_index = 0;
    if (!get_list(loader, root, "", "tile_sets", TILE_SET_COUNT, TILE_SET_COUNT, &sets, &set_count)) {
        return false;
    }
    cJSON_ArrayForEach (set_json, sets) {
        char field[MAX_FIELD_TEXT];
        const cJSON *tiles, *tile_json;
        const image_t *sheet;
        tile_set_t *set = &loader->assets->tile_sets[set_index];
        int index = 0;
        snprintf(field, sizeof field, "tile_sets[%d]", set_index);
        const char *file = get_sheet_name(loader, set_json, field);
        if (file == NULL || !get_list(loader, set_json, field, "tiles", 1, MAX_TILES, &tiles, &set->tile_count) ||
            !load_image(loader, file, &sheet)) {
            return false;
        }
        cJSON_ArrayForEach (tile_json, tiles) {
            if (!load_tile(loader, tile_json, field, file, index, sheet, &set->tiles[index])) {
                return false;
            }
            index++;
        }
        set_index++;
    }
    return true;
}

static bool load_pictures(loader_t *loader, const cJSON *root)
{
    static const char *const names[PICTURE_COUNT] = {"help", "map", "title", "victory"};
    const cJSON *pictures = cJSON_GetObjectItemCaseSensitive(root, "pictures");
    for (int i = 0; i < PICTURE_COUNT; i++) {
        char field[MAX_FIELD_TEXT];
        const image_t *image;
        snprintf(field, sizeof field, "pictures.%s", names[i]);
        const char *file = get_file_name(loader, cJSON_GetObjectItemCaseSensitive(pictures, names[i]), field);
        if (file == NULL || !load_image(loader, file, &image)) {
            return false;
        }
        if (image->width != PICTURE_W || image->height != PICTURE_H) {
            return fail(loader, "%s/%s: must be %dx%d pixels, not %dx%d", loader->directory, file, PICTURE_W, PICTURE_H,
                        image->width, image->height);
        }
        make_view(image, 0, 0, PICTURE_W, PICTURE_H, &loader->assets->pictures[i]);
    }
    return true;
}

/* ---- levels: 10 lines of hexadecimal tile numbers, one line per map row from the top ---- */

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

static bool is_blank(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

/* Reads one line into a map row and moves *cursor to the next line. Returns NULL, or what is wrong. */
static const char *parse_level_row(const char **cursor, int tile_count, level_map_t *map, int row)
{
    const char *at = *cursor;
    int col = 0;
    for (;;) {
        while (is_blank(*at)) {
            at++;
        }
        if (*at == '\n' || *at == '\0') {
            break;
        }

        int value = hex_digit(*at++);
        if (value >= 0 && hex_digit(*at) >= 0) {
            value = value * 16 + hex_digit(*at++);
        }
        if (value < 0 || !(is_blank(*at) || *at == '\n' || *at == '\0')) {
            return "expected tile numbers of two hexadecimal digits, separated by spaces";
        }
        if (value >= tile_count) {
            return "has a tile number that this level's tile set lacks";
        }
        if (col >= MAX_MAP_COLS) {
            return "has too many tiles (a row holds up to 201)";
        }
        map->tiles[col++][row] = (uint8_t)value;
    }

    if (row == 0) {
        map->width = col;
    }
    if (col < MIN_MAP_COLS) {
        return "has too few tiles (a row needs at least 12)";
    }
    if (col != map->width) {
        return "has a different number of tiles than line 1";
    }
    *cursor = *at == '\n' ? at + 1 : at;
    return NULL;
}

static const char *parse_level(const char *text, int tile_count, level_map_t *map, int *line)
{
    const char *cursor = text;
    for (int row = 0; row < MAP_ROWS; row++) {
        *line = row + 1;
        if (*cursor == '\0') {
            return "is missing (a level has 10 rows)";
        }
        const char *problem = parse_level_row(&cursor, tile_count, map, row);
        if (problem != NULL) {
            return problem;
        }
    }
    *line = MAP_ROWS + 1;
    while (is_blank(*cursor) || *cursor == '\n') {
        cursor++;
    }
    return *cursor == '\0' ? NULL : "is one too many (a level has 10 rows)";
}

static bool load_levels(loader_t *loader, const cJSON *root, const uint8_t *level_tile_set)
{
    const cJSON *list, *item;
    int count, index = 0;
    if (!get_list(loader, root, "", "levels", LEVEL_COUNT, LEVEL_COUNT, &list, &count)) {
        return false;
    }
    cJSON_ArrayForEach (item, list) {
        char field[MAX_FIELD_TEXT], path[MAX_PATH_TEXT];
        snprintf(field, sizeof field, "levels[%d]", index);
        const char *file = get_file_name(loader, item, field);
        if (file == NULL || !make_path(loader, path, file)) {
            return false;
        }
        char *text = read_text(path);
        if (text == NULL) {
            return fail(loader, "%s: cannot read this level", path);
        }
        int line = 0;
        const char *problem = parse_level(text, loader->assets->tile_sets[level_tile_set[index]].tile_count,
                                          &loader->assets->levels[index], &line);
        free(text);
        if (problem != NULL) {
            return fail(loader, "%s: line %d %s", path, line, problem);
        }
        index++;
    }
    return true;
}

/* ---- the whole set ---- */

/* The order fixes the palette, so every host numbers the colours alike. */
static bool load_all(loader_t *loader, const cJSON *root, const uint8_t *level_tile_set)
{
    assets_t *assets = loader->assets;
    int version, count;
    return get_int(loader, root, "", "version", MANIFEST_VERSION, MANIFEST_VERSION, &version) &&
           load_sprites(loader, root) &&
           load_frames(loader, cJSON_GetObjectItemCaseSensitive(root, "projectiles"), "projectiles", PROJECTILE_COUNT,
                       PROJECTILE_COUNT, assets->projectiles, &count) &&
           load_frames(loader, cJSON_GetObjectItemCaseSensitive(root, "digits"), "digits", DIGIT_COUNT, DIGIT_COUNT,
                       assets->digits, &count) &&
           load_tile_sets(loader, root) && load_pictures(loader, root) && load_levels(loader, root, level_tile_set);
}

static cJSON *load_manifest(loader_t *loader)
{
    char path[MAX_PATH_TEXT];
    if (!make_path(loader, path, MANIFEST_NAME)) {
        return NULL;
    }
    char *text = read_text(path);
    if (text == NULL) {
        fail(loader, "%s: not found. superkof --extract creates the assets folder from your MONKEY.RSC.", path);
        return NULL;
    }

    const char *end = text;
    cJSON *root = cJSON_ParseWithOpts(text, &end, 1);
    if (root == NULL) {
        int line = 1;
        for (const char *at = text; at < end; at++) {
            if (*at == '\n') {
                line++;
            }
        }
        fail(loader, "%s: not valid JSON near line %d", path, line);
    }
    free(text);
    return root;
}

assets_t *assets_load(const char *directory, const uint8_t level_tile_set[LEVEL_COUNT], char *error, size_t error_size)
{
    loader_t loader;
    loader.assets = NULL;
    loader.directory = directory;
    loader.error = error;
    loader.error_size = error_size;
    cJSON *root = load_manifest(&loader);
    if (root == NULL) {
        return NULL;
    }

    loader.assets = calloc(1, sizeof *loader.assets);
    if (loader.assets == NULL) {
        fail(&loader, "%s: out of memory", directory);
        cJSON_Delete(root);
        return NULL;
    }
    palette_init(&loader.assets->palette);

    bool ok = load_all(&loader, root, level_tile_set);
    cJSON_Delete(root);
    if (!ok) {
        assets_free(loader.assets);
        return NULL;
    }
    return loader.assets;
}

void assets_free(assets_t *assets)
{
    if (assets == NULL) {
        return;
    }
    for (int i = 0; i < assets->image_count; i++) {
        image_free(&assets->images[i]);
    }
    free(assets);
}
