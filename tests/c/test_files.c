/* test_files: making, checking and removing folders. Works in t_files/ under the current folder. */
#include <stdio.h>

#include "host/files.h"
#include "tests/c/check.h"

static void write_file(const char *path)
{
    FILE *file = fopen(path, "wb");

    CHECK(file != NULL);
    if (file != NULL) {
        fputs("x", file);
        fclose(file);
    }
}

int main(void)
{
    CHECK(files_remove_tree("t_files"));
    CHECK(files_kind("t_files") == FILE_KIND_NONE);
    CHECK(files_remove_tree("t_files")); /* a missing path is gone already */

    CHECK(files_make_directory("t_files"));
    CHECK(files_kind("t_files") == FILE_KIND_DIRECTORY);
    CHECK(files_directory_is_empty("t_files"));
    CHECK(!files_make_directory("t_files"));

    write_file("t_files/one.txt");
    CHECK(files_kind("t_files/one.txt") == FILE_KIND_FILE);
    CHECK(!files_directory_is_empty("t_files"));
    CHECK(!files_make_directory("t_files/one.txt"));

    CHECK(files_make_directory("t_files/a"));
    CHECK(files_make_directory("t_files/a/b"));
    write_file("t_files/a/b/c.txt");
    CHECK(files_remove_tree("t_files"));
    CHECK(files_kind("t_files") == FILE_KIND_NONE);

    write_file("t_files.txt");
    CHECK(files_remove_tree("t_files.txt"));
    CHECK(files_kind("t_files.txt") == FILE_KIND_NONE);
    return check_result();
}
