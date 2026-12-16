/* test_files: making, checking and removing folders. Works in t_files/ under the current folder. */
#if !defined(_WIN32) && !defined(__WATCOMC__)
#define _POSIX_C_SOURCE 200809L /* symlink, chmod and alarm in strict C99 */
#define TEST_POSIX_LINKS 1
#endif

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

#ifdef TEST_POSIX_LINKS
#include <sys/stat.h>
#include <unistd.h>

static bool exists(const char *path)
{
    return files_kind(path) != FILE_KIND_NONE;
}

/* Removing never follows a link: what it points to stays, and a link that points nowhere is no trouble. A folder that
 * cannot be read is not taken for empty, and a folder whose entries cannot be looked at fails instead of hanging. */
static void links_and_locked_folders(void)
{
    alarm(20); /* a hang is a failure */
    CHECK(files_make_directory("t_files"));
    CHECK(files_make_directory("t_files/keep"));
    write_file("t_files/keep/k.txt");
    CHECK(files_make_directory("t_files/tree"));
    CHECK(symlink("../keep", "t_files/tree/link") == 0);
    CHECK(symlink("nowhere", "t_files/tree/dangling") == 0);
    CHECK(files_remove_tree("t_files/tree"));
    CHECK(!exists("t_files/tree"));
    CHECK(exists("t_files/keep/k.txt"));

    CHECK(symlink("keep", "t_files/top") == 0);
    CHECK(files_remove_tree("t_files/top"));
    CHECK(exists("t_files/keep/k.txt"));

    if (geteuid() != 0) { /* permissions do not stop root */
        CHECK(files_make_directory("t_files/locked"));
        write_file("t_files/locked/l.txt");
        CHECK(chmod("t_files/locked", 0) == 0);
        CHECK(!files_directory_is_empty("t_files/locked"));
        CHECK(chmod("t_files/locked", 0400) == 0); /* listed, but its entries cannot be looked at */
        CHECK(!files_remove_tree("t_files/locked"));
        CHECK(chmod("t_files/locked", 0700) == 0);
        CHECK(exists("t_files/locked/l.txt"));
    }
    CHECK(files_remove_tree("t_files"));
    alarm(0);
}
#endif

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
#ifdef TEST_POSIX_LINKS
    links_and_locked_folders();
#endif
    return check_result();
}
