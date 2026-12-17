#include "app/find_assets.h"

#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "extract/extract.h"
#include "host/files.h"
#include "host/host.h"

enum {
    MAX_PATH_LENGTH = 512,
    BASE_COUNT = 4
};

static const char *const rsc_names[] = {"MONKEY.RSC", "monkey.rsc", "orig/MONKEY.RSC", "orig/monkey.rsc"};

/* The folders searched, in order: the current one, the program's, and up to two above the program's, which is where
 * the project's folder is for build/ and build/Release/. Each ends in a separator, or is "" for the current one. */
static bool base_folder(int index, char *base, size_t size)
{
    static const char *const above_program[] = {"", "../", "../../"};
    int length = index == 0 ? snprintf(base, size, "%s", "")
                            : snprintf(base, size, "%s%s", host_program_directory(), above_program[index - 1]);

    if (index > 0 && host_program_directory()[0] == '\0') {
        return false; /* the program's folder is unknown */
    }
    return length >= 0 && (size_t)length < size;
}

static bool has_manifest(const char *base)
{
    char path[MAX_PATH_LENGTH];
    int length = snprintf(path, sizeof path, "%sassets/manifest.jsn", base);

    return length > 0 && length < MAX_PATH_LENGTH && files_kind(path) == FILE_KIND_FILE;
}

static void show_no_assets(void)
{
    char message[MAX_PATH_LENGTH * 2];
    snprintf(message, sizeof message,
             "There is no assets folder and no MONKEY.RSC in the current folder, nor in or up to two folders "
             "above\n%s\n\nPut MONKEY.RSC from your copy of the game beside the program and start it again, or name "
             "an assets folder with --assets DIR.",
             host_program_directory());
    host_show_error(message);
}

static bool is_separator(char c)
{
    return c == '/' || c == '\\';
}

void assets_folder_for(const char *rsc_path, char *assets, size_t size)
{
    char folder[MAX_PATH_LENGTH];
    size_t end = strlen(rsc_path);

    snprintf(folder, sizeof folder, "%s", rsc_path);
    end = end < sizeof folder ? end : sizeof folder - 1;
    while (end > 0 && !is_separator(folder[end - 1])) {
        end--;
    }
    folder[end] = '\0'; /* the RSC's folder, ending in a separator, or "" */
    size_t name_start = end > 0 ? end - 1 : 0;
    while (name_start > 0 && !is_separator(folder[name_start - 1])) {
        name_start--;
    }
    const char *name = folder + name_start;
    size_t name_length = end > name_start ? end - name_start - 1 : 0;
    bool in_orig = name_length == 4;
    for (size_t i = 0; in_orig && i < 4; i++) {
        in_orig = tolower((unsigned char)name[i]) == "orig"[i];
    }
    if (in_orig) {
        folder[name_start] = '\0';
    }
    snprintf(assets, size, "%sassets", folder);
}

bool find_rsc(char *rsc, size_t rsc_size, char *assets, size_t assets_size)
{
    for (int index = 0; index < BASE_COUNT; index++) {
        char base[MAX_PATH_LENGTH];
        if (!base_folder(index, base, sizeof base)) {
            continue;
        }
        for (size_t n = 0; n < sizeof rsc_names / sizeof rsc_names[0]; n++) {
            int length = snprintf(rsc, rsc_size, "%s%s", base, rsc_names[n]);
            if (length > 0 && (size_t)length < rsc_size && files_kind(rsc) == FILE_KIND_FILE) {
                snprintf(assets, assets_size, "%sassets", base);
                return true;
            }
        }
    }
    return false;
}

const char *find_assets(void)
{
    static char path[MAX_PATH_LENGTH];
    char rsc[MAX_PATH_LENGTH], error[1024];

    for (int index = 0; index < BASE_COUNT; index++) {
        char base[MAX_PATH_LENGTH];
        if (base_folder(index, base, sizeof base) && has_manifest(base)) {
            snprintf(path, sizeof path, "%sassets", base);
            return path;
        }
    }
    if (!find_rsc(rsc, sizeof rsc, path, sizeof path)) {
        show_no_assets();
        return NULL;
    }
    printf("Extracting the art from %s...\n", rsc);
    fflush(stdout);
    if (!extract_assets(rsc, path, false, error, sizeof error)) {
        host_show_error(error);
        return NULL;
    }
    return path;
}
