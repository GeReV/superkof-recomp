/* files.h: folders, on every system the game runs on. Files themselves go through C's stdio, and renaming through its
 * rename(). */
#ifndef SUPERKOF_HOST_FILES_H
#define SUPERKOF_HOST_FILES_H

#include <stdbool.h>

typedef enum file_kind {
    FILE_KIND_NONE,
    FILE_KIND_FILE,
    FILE_KIND_DIRECTORY
} file_kind_t;

file_kind_t files_kind(const char *path);

/* False if something is there already, or the folder cannot be made. */
bool files_make_directory(const char *path);

/* False also when the folder cannot be read. */
bool files_directory_is_empty(const char *path);

/* Removes a file, or a folder with all that is in it. A link is removed itself, never what it points to. True if
 * nothing is left at path. */
bool files_remove_tree(const char *path);

#endif
