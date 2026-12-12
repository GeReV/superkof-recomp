#include "app/find_assets.h"

#include <stdbool.h>
#include <stdio.h>

#include "host/host.h"

enum { MAX_PATH_LENGTH = 512 };

static bool has_manifest(const char *directory)
{
    char path[MAX_PATH_LENGTH];
    int length = snprintf(path, sizeof path, "%s/manifest.jsn", directory);
    FILE *file = length > 0 && length < MAX_PATH_LENGTH ? fopen(path, "rb") : NULL;
    if (file == NULL) {
        return false;
    }
    fclose(file);
    return true;
}

static void show_no_assets(void)
{
    char message[MAX_PATH_LENGTH * 2];
    snprintf(message, sizeof message,
             "There is no assets folder in the current folder, nor in or up to two folders above\n%s\n\n"
             "Run tools/extract_assets to create it from your MONKEY.RSC, or name one with --assets DIR.",
             host_program_directory());
    host_show_error(message);
}

const char *find_assets(void)
{
    static const char *const near_program[] = {"assets", "../assets", "../../assets"};
    static char path[MAX_PATH_LENGTH];
    if (has_manifest("assets")) {
        return "assets";
    }
    for (size_t i = 0; i < sizeof near_program / sizeof near_program[0]; i++) {
        int length = snprintf(path, sizeof path, "%s%s", host_program_directory(), near_program[i]);
        if (length > 0 && length < MAX_PATH_LENGTH && has_manifest(path)) {
            return path;
        }
    }
    show_no_assets();
    return NULL;
}
