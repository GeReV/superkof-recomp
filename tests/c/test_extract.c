/* test_extract: what the extractor refuses, and that it never leaves new files behind. The pictures themselves are
 * compared with an independent decoder in tests/tools/test_extract_assets.py, which needs the real MONKEY.RSC. */
#include <stdio.h>
#include <string.h>

#include "extract/extract.h"
#include "host/files.h"
#include "tests/c/check.h"

#define ROOT "t_extract"

static char error[512];

static void write_file(const char *path, const char *text)
{
    FILE *file = fopen(path, "wb");

    CHECK(file != NULL);
    if (file != NULL) {
        fputs(text, file);
        fclose(file);
    }
}

static bool has_text(const char *path, const char *text)
{
    char found[64] = {0};
    FILE *file = fopen(path, "rb");

    if (file == NULL) {
        return false;
    }
    size_t size = fread(found, 1, sizeof found - 1, file);
    fclose(file);
    return size == strlen(text) && memcmp(found, text, size) == 0;
}

static void fresh_root(void)
{
    CHECK(files_remove_tree(ROOT));
    CHECK(files_make_directory(ROOT));
}

static void wrong_file_is_refused_by_sha(void)
{
    fresh_root();
    write_file(ROOT "/wrong.rsc", "0123456789");
    CHECK(!extract_assets(ROOT "/wrong.rsc", ROOT "/assets", false, error, sizeof error));
    CHECK_STR_CONTAINS(error, "sha256");
    CHECK_STR_CONTAINS(error, ROOT "/wrong.rsc");
    CHECK(files_kind(ROOT "/assets") == FILE_KIND_NONE);
}

static void missing_file_is_named(void)
{
    fresh_root();
    CHECK(!extract_assets(ROOT "/nowhere.rsc", ROOT "/assets", false, error, sizeof error));
    CHECK_STR_CONTAINS(error, ROOT "/nowhere.rsc");
    CHECK(files_kind(ROOT "/assets") == FILE_KIND_NONE);
}

static void short_file_names_the_block(void)
{
    static const uint8_t zeros[100] = {0};

    fresh_root();
    CHECK(!extract_assets_from(zeros, sizeof zeros, ROOT "/assets", false, error, sizeof error));
    CHECK_STR_CONTAINS(error, "projectile 0");
    CHECK(files_kind(ROOT "/assets") == FILE_KIND_NONE);
    CHECK(files_kind(ROOT "/assets.new") == FILE_KIND_NONE);
}

static void existing_assets_need_force(void)
{
    static const uint8_t zeros[100] = {0};

    fresh_root();
    CHECK(files_make_directory(ROOT "/assets"));
    CHECK(files_make_directory(ROOT "/assets/mine"));
    write_file(ROOT "/assets/manifest.jsn", "{}");
    write_file(ROOT "/assets/mine/x.txt", "my edit");
    CHECK(!extract_assets_from(zeros, sizeof zeros, ROOT "/assets", false, error, sizeof error));
    CHECK_STR_CONTAINS(error, "--force");
    CHECK(has_text(ROOT "/assets/manifest.jsn", "{}"));
    CHECK(has_text(ROOT "/assets/mine/x.txt", "my edit"));
    /* With force the bad input still fails, before the old folder is touched. */
    CHECK(!extract_assets_from(zeros, sizeof zeros, ROOT "/assets", true, error, sizeof error));
    CHECK_STR_CONTAINS(error, "projectile 0");
    CHECK(has_text(ROOT "/assets/mine/x.txt", "my edit"));
    CHECK(files_kind(ROOT "/assets.new") == FILE_KIND_NONE);
    CHECK(files_kind(ROOT "/assets.old") == FILE_KIND_NONE);
}

static void foreign_folder_is_never_replaced(void)
{
    static const uint8_t zeros[100] = {0};

    fresh_root();
    CHECK(files_make_directory(ROOT "/letters"));
    write_file(ROOT "/letters/letter.txt", "keep me");
    CHECK(!extract_assets_from(zeros, sizeof zeros, ROOT "/letters", true, error, sizeof error));
    CHECK_STR_CONTAINS(error, "manifest.jsn");
    CHECK(has_text(ROOT "/letters/letter.txt", "keep me"));
    write_file(ROOT "/afile", "a file");
    CHECK(!extract_assets_from(zeros, sizeof zeros, ROOT "/afile", true, error, sizeof error));
    CHECK(has_text(ROOT "/afile", "a file"));
}

/* A folder this program made while extracting has EXTRACT_MARKER in it. */
static void make_ours(const char *folder)
{
    char marker[256];

    CHECK(files_make_directory(folder));
    snprintf(marker, sizeof marker, "%s/%s", folder, EXTRACT_MARKER);
    write_file(marker, "");
}

static void leftovers_are_cleared(void)
{
    static const uint8_t zeros[100] = {0};

    fresh_root();
    make_ours(ROOT "/assets.new");
    make_ours(ROOT "/assets.old");
    write_file(ROOT "/assets.new/junk", "junk");
    write_file(ROOT "/assets.old/junk", "junk");
    CHECK(!extract_assets_from(zeros, sizeof zeros, ROOT "/assets", false, error, sizeof error));
    CHECK_STR_CONTAINS(error, "projectile 0");
    CHECK(files_kind(ROOT "/assets.new") == FILE_KIND_NONE);
    CHECK(files_kind(ROOT "/assets.old") == FILE_KIND_NONE);
}

/* assets.old and assets.new are natural names for a player's own copies. Only folders this program marked go. */
static void the_players_copies_stay(void)
{
    static const uint8_t zeros[100] = {0};

    fresh_root();
    CHECK(files_make_directory(ROOT "/assets"));
    write_file(ROOT "/assets/manifest.jsn", "{}");
    CHECK(files_make_directory(ROOT "/assets.old"));
    write_file(ROOT "/assets.old/manifest.jsn", "{\"mine\": 1}");
    CHECK(files_make_directory(ROOT "/assets.new"));
    write_file(ROOT "/assets.new/mine.txt", "mine");

    CHECK(!extract_assets_from(zeros, sizeof zeros, ROOT "/assets", false, error, sizeof error));
    CHECK_STR_CONTAINS(error, "--force");
    CHECK(has_text(ROOT "/assets.old/manifest.jsn", "{\"mine\": 1}"));
    CHECK(has_text(ROOT "/assets.new/mine.txt", "mine"));

    CHECK(!extract_assets_from(zeros, sizeof zeros, ROOT "/assets", true, error, sizeof error));
    CHECK_STR_CONTAINS(error, ROOT "/assets.new");
    CHECK(has_text(ROOT "/assets.old/manifest.jsn", "{\"mine\": 1}"));
    CHECK(has_text(ROOT "/assets.new/mine.txt", "mine"));
    CHECK(has_text(ROOT "/assets/manifest.jsn", "{}"));

    /* Moved away by the player for a fresh extraction: it stays where they put it. */
    CHECK(files_remove_tree(ROOT "/assets"));
    CHECK(files_remove_tree(ROOT "/assets.new"));
    CHECK(!extract_assets_from(zeros, sizeof zeros, ROOT "/assets", false, error, sizeof error));
    CHECK_STR_CONTAINS(error, "projectile 0");
    CHECK(files_kind(ROOT "/assets") == FILE_KIND_NONE);
    CHECK(has_text(ROOT "/assets.old/manifest.jsn", "{\"mine\": 1}"));
}

/* A run killed between moving the old folder away and putting the new one in place: the old one comes back, without
 * the mark. */
static void a_moved_away_folder_comes_back(void)
{
    static const uint8_t zeros[100] = {0};

    fresh_root();
    make_ours(ROOT "/assets.old");
    write_file(ROOT "/assets.old/manifest.jsn", "{}");
    CHECK(!extract_assets_from(zeros, sizeof zeros, ROOT "/assets", false, error, sizeof error));
    CHECK_STR_CONTAINS(error, "--force");
    CHECK(has_text(ROOT "/assets/manifest.jsn", "{}"));
    CHECK(files_kind(ROOT "/assets/" EXTRACT_MARKER) == FILE_KIND_NONE);
    CHECK(files_kind(ROOT "/assets.old") == FILE_KIND_NONE);
}

/* Tab completion adds the slash. */
static void a_trailing_slash_is_the_same_folder(void)
{
    static const uint8_t zeros[100] = {0};

    fresh_root();
    CHECK(!extract_assets_from(zeros, sizeof zeros, ROOT "/assets/", false, error, sizeof error));
    CHECK_STR_CONTAINS(error, "projectile 0");
    CHECK(files_kind(ROOT "/assets") == FILE_KIND_NONE);
}

static void unwritable_parent_fails_cleanly(void)
{
    static const uint8_t zeros[100] = {0};

    fresh_root();
    write_file(ROOT "/afile", "a file");
    CHECK(!extract_assets_from(zeros, sizeof zeros, ROOT "/afile/assets", false, error, sizeof error));
    CHECK_STR_CONTAINS(error, ROOT "/afile/assets");
    CHECK(has_text(ROOT "/afile", "a file"));
}

int main(void)
{
    wrong_file_is_refused_by_sha();
    missing_file_is_named();
    short_file_names_the_block();
    existing_assets_need_force();
    foreign_folder_is_never_replaced();
    leftovers_are_cleared();
    the_players_copies_stay();
    a_moved_away_folder_comes_back();
    a_trailing_slash_is_the_same_folder();
    unwritable_parent_fails_cleanly();
    CHECK(files_remove_tree(ROOT));
    return check_result();
}
