#if !defined(_WIN32) && !defined(__WATCOMC__)
#define _POSIX_C_SOURCE 200809L /* stat, mkdir, opendir and S_ISDIR in strict C99 */
#endif

#include "host/files.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#if defined(_WIN32) && !defined(__WATCOMC__)
#include <direct.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif defined(__WATCOMC__)
#include <direct.h>
#else
#include <dirent.h>
#include <unistd.h>
#endif

enum { MAX_PATH_LENGTH = 512 };

enum file_kind files_kind(const char *path)
{
#if defined(_WIN32) && !defined(__WATCOMC__)
    struct _stat info;
    if (_stat(path, &info) != 0) {
        return FILE_KIND_NONE;
    }
    return (info.st_mode & _S_IFMT) == _S_IFDIR ? FILE_KIND_DIRECTORY : FILE_KIND_FILE;
#else
    struct stat info;
    if (stat(path, &info) != 0) {
        return FILE_KIND_NONE;
    }
    return S_ISDIR(info.st_mode) ? FILE_KIND_DIRECTORY : FILE_KIND_FILE;
#endif
}

bool files_make_directory(const char *path)
{
#if defined(_WIN32) && !defined(__WATCOMC__)
    return _mkdir(path) == 0;
#elif defined(__WATCOMC__)
    return mkdir(path) == 0;
#else
    return mkdir(path, 0777) == 0;
#endif
}

static bool remove_directory(const char *path)
{
#if defined(_WIN32) && !defined(__WATCOMC__)
    return _rmdir(path) == 0;
#else
    return rmdir(path) == 0;
#endif
}

/* Calls visit for each name in the folder but "." and "..", until it returns false. False if the folder cannot be
 * read, or a visit returned false. */
typedef bool (*name_visitor)(const char *folder, const char *name, void *context);

static bool is_self_or_parent(const char *name)
{
    return strcmp(name, ".") == 0 || strcmp(name, "..") == 0;
}

static bool visit_names(const char *folder, name_visitor visit, void *context)
{
#if defined(_WIN32) && !defined(__WATCOMC__)
    char pattern[MAX_PATH_LENGTH];
    WIN32_FIND_DATAA found;
    int length = snprintf(pattern, sizeof pattern, "%s/*", folder);
    if (length < 0 || length >= MAX_PATH_LENGTH) {
        return false;
    }
    HANDLE search = FindFirstFileA(pattern, &found);
    if (search == INVALID_HANDLE_VALUE) {
        return false;
    }
    bool ok = true;
    do {
        if (!is_self_or_parent(found.cFileName) && !visit(folder, found.cFileName, context)) {
            ok = false;
            break;
        }
    } while (FindNextFileA(search, &found));
    FindClose(search);
    return ok;
#else
    DIR *directory = opendir(folder);
    if (directory == NULL) {
        return false;
    }
    bool ok = true;
    for (struct dirent *entry = readdir(directory); entry != NULL; entry = readdir(directory)) {
        if (!is_self_or_parent(entry->d_name) && !visit(folder, entry->d_name, context)) {
            ok = false;
            break;
        }
    }
    closedir(directory);
    return ok;
#endif
}

static bool stop_at_first(const char *folder, const char *name, void *context)
{
    (void)folder;
    (void)name;
    *(bool *)context = false;
    return false;
}

bool files_directory_is_empty(const char *path)
{
    bool empty = true;

    visit_names(path, stop_at_first, &empty);
    return empty;
}

static bool remove_one(const char *folder, const char *name, void *context)
{
    char path[MAX_PATH_LENGTH];
    int length = snprintf(path, sizeof path, "%s/%s", folder, name);

    (void)context;
    if (length < 0 || length >= MAX_PATH_LENGTH) {
        return false;
    }
    return files_remove_tree(path);
}

bool files_remove_tree(const char *path)
{
    switch (files_kind(path)) {
    case FILE_KIND_NONE:
        return true;
    case FILE_KIND_FILE:
        return remove(path) == 0;
    case FILE_KIND_DIRECTORY:
        break;
    }
    /* Removing while listing is not safe everywhere: list again until the folder is empty. */
    while (!files_directory_is_empty(path)) {
        if (!visit_names(path, remove_one, NULL)) {
            return false;
        }
    }
    return remove_directory(path);
}
