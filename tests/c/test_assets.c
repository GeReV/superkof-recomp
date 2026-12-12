/* Loads the folders that tests/tools/make_fixture.py wrote into fixtures/. */
#include <stdlib.h>

#include "render/assets.h"
#include "tests/c/check.h"

static const uint8_t tile_sets[LEVEL_COUNT] = {0};

static struct assets *load(const char *name, char *error, size_t error_size)
{
    char path[256];
    snprintf(path, sizeof path, "fixtures/%s", name);
    error[0] = '\0';
    return assets_load(path, tile_sets, error, error_size);
}

static void test_valid(void)
{
    char error[512];
    struct assets *assets = load("valid", error, sizeof error);
    CHECK(assets != NULL);
    if (assets == NULL) {
        fprintf(stderr, "    %s\n", error);
        return;
    }

    const struct sprite *sprite = &assets->sprites[0];
    CHECK(sprite->frame_count == 2);
    CHECK(sprite->frames[0].cols == 2 && sprite->frames[0].rows == 8);
    CHECK(sprite->frames[0].view.width == 16 && sprite->frames[0].view.height == 8);
    CHECK(sprite->frames[0].view.stride == 32);
    CHECK(sprite->frames[0].view.pixels[0] == 4);
    CHECK(sprite->frames[0].view.pixels[1] == COLOR_TRANSPARENT);
    CHECK(sprite->frames[1].view.pixels[0] == 16); /* the first colour EGA lacks */
    CHECK(sprite->frames[1].draw_dx == -3 && sprite->frames[1].draw_dy == 4);
    CHECK(assets->palette.count == 17);

    CHECK(assets->tile_sets[5].tile_count == 27);
    CHECK(assets->tile_sets[0].tiles[26].frame_count == 2);
    CHECK(assets->tile_sets[0].tiles[26].attribute == 3);
    CHECK(assets->tile_sets[0].tiles[0].frames[1].width == TILE_SIZE);
    CHECK(assets->pictures[PICTURE_VICTORY].width == PICTURE_W);

    CHECK(assets->levels[0].width == 12);
    CHECK(assets->levels[0].tiles[3][9] == 0x1a); /* column 3, bottom row */
    CHECK(assets->levels[0].tiles[9][3] == 0);
    assets_free(assets);
}

static void test_crlf_level(void)
{
    char error[512];
    struct assets *assets = load("crlf", error, sizeof error);
    CHECK(assets != NULL);
    if (assets != NULL) {
        CHECK(assets->levels[0].width == 12);
        CHECK(assets->levels[0].tiles[3][9] == 0x1a);
    }
    assets_free(assets);
}

static void test_every_png_kind_loads_the_same(void)
{
    static const char *const names[] = {"rgba", "rgb", "rgb16", "indexed", "indexed1"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        struct palette palette;
        struct image image;
        char path[256], error[512] = "";
        snprintf(path, sizeof path, "fixtures/formats/%s.png", names[i]);
        palette_init(&palette);
        bool ok = image_load(&image, path, &palette, error, sizeof error);
        CHECK(ok);
        if (ok) {
            CHECK(image.width == 3 && image.height == 1);
            CHECK(image.pixels[0] == 4 && image.pixels[1] == 16 && image.pixels[2] == 4);
        } else {
            fprintf(stderr, "    %s\n", error);
        }
        image_free(&image);
    }
}

static void test_broken_sets(void)
{
    static const struct {
        const char *fixture, *first, *second;
    } cases[] = {
        {"nowhere", "manifest.jsn", "extract_assets"},
        {"bad_json", "manifest.jsn", "line 4"},
        {"array_json", "manifest.jsn", "version"},
        {"version_2", "manifest.jsn", "version"},
        {"no_w", "manifest.jsn", "sprites[0].frames[0].w"},
        {"cols_text", "manifest.jsn", "sprites[0].frames[0].cols"},
        {"x_fraction", "manifest.jsn", "sprites[0].frames[0].x"},
        {"x_negative", "manifest.jsn", "sprites[0].frames[0].x"},
        {"x_huge", "manifest.jsn", "sprites[0].frames[0].x"},
        {"few_sprites", "sprites", "44"},
        {"many_frames", "sprites[0].frames", "13"},
        {"no_frames", "sprites[0].frames", "13"},
        {"no_levels", "manifest.jsn", "levels"},
        {"file_number", "manifest.jsn", "digits.file"},
        {"frame_outside", "spr00.png", "frame 0"},
        {"tile_outside", "set1.png", "tile 5"},
        {"picture_small", "pic.png", "192x160"},
        {"png_missing", "digits.png", ""},
        {"png_cut", "digits.png", ""},
        {"half_alpha", "digits.png", "partly transparent"},
        {"many_colours", "digits.png", "255"},
        {"row_short", "lev01.txt", "line 3"},
        {"nine_rows", "lev01.txt", "line 10"},
        {"eleven_rows", "lev01.txt", "line 11"},
        {"bad_tile", "lev01.txt", "line 5"},
        {"not_hex", "lev01.txt", "line 2"},
        {"three_digits", "lev01.txt", "line 2"},
        {"narrow", "lev01.txt", "line 1"},
        {"wide", "lev01.txt", "line 1"},
        {"level_empty", "lev01.txt", "line 1"},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        char error[512];
        struct assets *assets = load(cases[i].fixture, error, sizeof error);
        if (assets != NULL) {
            fprintf(stderr, "    fixture %s loaded\n", cases[i].fixture);
        }
        CHECK(assets == NULL);
        CHECK_STR_CONTAINS(error, cases[i].first);
        CHECK_STR_CONTAINS(error, cases[i].second);
        assets_free(assets);
    }
}

static void test_short_error_buffer(void)
{
    char error[8];
    CHECK(load("nowhere", error, sizeof error) == NULL);
    CHECK(strlen(error) < sizeof error);
}

int main(void)
{
    test_valid();
    test_crlf_level();
    test_every_png_kind_loads_the_same();
    test_broken_sets();
    test_short_error_buffer();
    return check_result();
}
