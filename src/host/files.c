#if !defined(_WIN32) && !defined(__WATCOMC__)
#define _POSIX_C_SOURCE 200809L /* stat, mkdir, opendir and S_ISDIR in strict C99 */
#endif

#include "host/files.h"

#include <errno.h>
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

enum {
    MAX_PATH_LENGTH = 512
};

file_kind_t files_kind(const char *path)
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
typedef bool (*name_visitor_t)(const char *folder, const char *name, void *context);

static bool is_self_or_parent(const char *name)
{
    return strcmp(name, ".") == 0 || strcmp(name, "..") == 0;
}

static bool visit_names(const char *folder, name_visitor_t visit, void *context)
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

typedef struct first_name {
    bool found;
} first_name_t;

static bool stop_at_first(const char *folder, const char *name, void *context)
{
    (void)folder;
    (void)name;
    ((first_name_t *)context)->found = true;
    return false;
}

bool files_directory_is_empty(const char *path)
{
    first_name_t first;
    first.found = false;

    /* A folder that cannot be read is not called empty: something may be in it. */
    return visit_names(path, stop_at_first, &first) && !first.found;
}

typedef enum entry_kind {
    ENTRY_GONE,
    ENTRY_FOLDER,
    ENTRY_OTHER,
    ENTRY_UNKNOWN
} entry_kind_t;

/* What is at path, without following a link: a link, or a Windows junction, is removed itself, never what it points
 * to. ENTRY_GONE only when the system says nothing is there. */
static entry_kind_t entry_kind(const char *path)
{
#if defined(_WIN32) && !defined(__WATCOMC__)
    DWORD attributes = GetFileAttributesA(path);
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        DWORD problem = GetLastError();
        return problem == ERROR_FILE_NOT_FOUND || problem == ERROR_PATH_NOT_FOUND ? ENTRY_GONE : ENTRY_UNKNOWN;
    }
    if ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0 && (attributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0) {
        return ENTRY_FOLDER;
    }
    return ENTRY_OTHER;
#elif defined(__WATCOMC__)
    struct stat info; /* DOS has no links */
    if (stat(path, &info) != 0) {
        return errno == ENOENT ? ENTRY_GONE : ENTRY_UNKNOWN;
    }
    return S_ISDIR(info.st_mode) ? ENTRY_FOLDER : ENTRY_OTHER;
#else
    struct stat info;
    if (lstat(path, &info) != 0) {
        return errno == ENOENT ? ENTRY_GONE : ENTRY_UNKNOWN;
    }
    return S_ISDIR(info.st_mode) ? ENTRY_FOLDER : ENTRY_OTHER;
#endif
}

/* Removes a file, a link or a junction itself. */
static bool remove_other(const char *path)
{
#if defined(_WIN32) && !defined(__WATCOMC__)
    DWORD attributes = GetFileAttributesA(path);
    if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        return RemoveDirectoryA(path) != 0; /* a junction or a link to a folder */
    }
    if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_READONLY) != 0) {
        SetFileAttributesA(path, attributes & ~(DWORD)FILE_ATTRIBUTE_READONLY);
    }
#endif
    return remove(path) == 0;
}

typedef struct removal {
    int removed;
} removal_t;

static bool remove_entry(const char *path, removal_t *removal);

static bool remove_one(const char *folder, const char *name, void *context)
{
    char path[MAX_PATH_LENGTH];
    int length = snprintf(path, sizeof path, "%s/%s", folder, name);

    if (length < 0 || length >= MAX_PATH_LENGTH) {
        return false;
    }
    return remove_entry(path, context);
}

static bool remove_entry(const char *path, removal_t *removal)
{
    switch (entry_kind(path)) {
    case ENTRY_GONE:
        return true;
    case ENTRY_UNKNOWN:
        return false;
    case ENTRY_OTHER:
        if (!remove_other(path)) {
            return false;
        }
        removal->removed++;
        return true;
    case ENTRY_FOLDER:
        break;
    }
    /* Removing while listing is not safe everywhere: list again until the folder is empty, and give up when a
     * listing removes nothing. */
    while (!files_directory_is_empty(path)) {
        removal_t pass;
        pass.removed = 0;
        if (!visit_names(path, remove_one, &pass) || pass.removed == 0) {
            return false;
        }
    }
    if (!remove_directory(path)) {
        return false;
    }
    removal->removed++;
    return true;
}

bool files_remove_tree(const char *path)
{
    removal_t removal;
    removal.removed = 0;

    return remove_entry(path, &removal);
}
