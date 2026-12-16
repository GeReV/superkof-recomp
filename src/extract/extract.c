#include "extract/extract.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "extract/rsc.h"
#include "extract/sha256.h"
#include "extract/write.h"
#include "host/files.h"

enum { MAX_PATH_LENGTH = 512 };

static const char manifest_name[] = "manifest.jsn";

static bool has_manifest(const char *folder)
{
    char path[MAX_PATH_LENGTH];
    int length = snprintf(path, sizeof path, "%s/%s", folder, manifest_name);

    return length > 0 && length < MAX_PATH_LENGTH && files_kind(path) == FILE_KIND_FILE;
}

/* check_output of the former tools/extract_assets. */
static bool check_output(const char *out, bool force, char *error, size_t error_size)
{
    switch (files_kind(out)) {
    case FILE_KIND_NONE:
        return true;
    case FILE_KIND_FILE:
        snprintf(error, error_size, "%s exists and is not a folder", out);
        return false;
    case FILE_KIND_DIRECTORY:
        break;
    }
    if (files_directory_is_empty(out)) {
        return true;
    }
    if (!has_manifest(out)) {
        snprintf(error, error_size, "%s is not an assets folder (it has no %s); choose another folder", out,
                 manifest_name);
        return false;
    }
    if (!force) {
        snprintf(error, error_size, "%s already exists and may hold your edits; use --force to replace it", out);
        return false;
    }
    return true;
}

/* A run that was stopped part way may have left <out>.new, or moved the old folder to <out>.old and not yet put the
 * new one in its place. The old one goes back; whatever else is left is ours to remove. */
static bool clear_leftovers(const char *out, const char *fresh, const char *old, char *error, size_t error_size)
{
    if (files_kind(out) == FILE_KIND_NONE && files_kind(old) == FILE_KIND_DIRECTORY && has_manifest(old)) {
        if (rename(old, out) != 0) {
            snprintf(error, error_size, "cannot move %s back to %s", old, out);
            return false;
        }
    }
    if (!files_remove_tree(fresh) || !files_remove_tree(old)) {
        snprintf(error, error_size, "cannot remove %s or %s, left from an earlier run", fresh, old);
        return false;
    }
    return true;
}

/* Puts fresh in the place of out, keeping the old folder until the new one is there. */
static bool swap_in(const char *out, const char *fresh, const char *old, char *error, size_t error_size)
{
    bool had_old = files_kind(out) != FILE_KIND_NONE;

    if (had_old && rename(out, old) != 0) {
        snprintf(error, error_size, "cannot move %s aside", out);
        return false;
    }
    if (rename(fresh, out) != 0) {
        snprintf(error, error_size, "cannot rename %s to %s", fresh, out);
        if (had_old) {
            rename(old, out);
        }
        return false;
    }
    if (had_old && !files_remove_tree(old)) {
        snprintf(error, error_size, "wrote %s, but cannot remove the old folder %s", out, old);
        return false;
    }
    return true;
}

bool extract_assets_from(const uint8_t *data, size_t size, const char *out_dir, bool force, char *error,
                         size_t error_size)
{
    char fresh[MAX_PATH_LENGTH], old[MAX_PATH_LENGTH];
    int fresh_length = snprintf(fresh, sizeof fresh, "%s.new", out_dir);
    int old_length = snprintf(old, sizeof old, "%s.old", out_dir);

    if (fresh_length < 0 || fresh_length >= MAX_PATH_LENGTH || old_length < 0 || old_length >= MAX_PATH_LENGTH) {
        snprintf(error, error_size, "%s: the path is too long", out_dir);
        return false;
    }
    if (!clear_leftovers(out_dir, fresh, old, error, error_size) || !check_output(out_dir, force, error, error_size)) {
        return false;
    }
    if (!files_make_directory(fresh)) {
        snprintf(error, error_size, "cannot write %s: cannot make %s", out_dir, fresh);
        return false;
    }
    struct rsc rsc;
    rsc.data = data;
    rsc.size = size;
    rsc.error = error;
    rsc.error_size = error_size;
    rsc.failed = false;
    if (!write_assets(&rsc, fresh)) {
        files_remove_tree(fresh);
        return false;
    }
    if (!swap_in(out_dir, fresh, old, error, error_size)) {
        files_remove_tree(fresh);
        return false;
    }
    return true;
}

static uint8_t *read_whole(const char *path, size_t *size, char *error, size_t error_size)
{
    FILE *file = fopen(path, "rb");

    if (file == NULL) {
        snprintf(error, error_size, "cannot read %s: %s", path, strerror(errno));
        return NULL;
    }
    uint8_t *data = NULL;
    size_t used = 0, room = 0;
    for (;;) {
        if (used == room) {
            room = room == 0 ? 65536 : room * 2;
            uint8_t *bigger = realloc(data, room);
            if (bigger == NULL) {
                free(data);
                fclose(file);
                snprintf(error, error_size, "cannot read %s: not enough memory", path);
                return NULL;
            }
            data = bigger;
        }
        size_t got = fread(data + used, 1, room - used, file);
        used += got;
        if (got == 0) {
            break;
        }
    }
    bool failed = ferror(file) != 0;
    fclose(file);
    if (failed) {
        free(data);
        snprintf(error, error_size, "cannot read %s", path);
        return NULL;
    }
    *size = used;
    return data;
}

bool extract_assets(const char *rsc_path, const char *out_dir, bool force, char *error, size_t error_size)
{
    size_t size = 0;
    uint8_t *data = read_whole(rsc_path, &size, error, error_size);

    if (data == NULL) {
        return false;
    }
    uint8_t digest[32];
    char hex[65];
    sha256(data, size, digest);
    sha256_hex(digest, hex);
    if (strcmp(hex, EXTRACT_RSC_SHA256) != 0) {
        snprintf(error, error_size, "%s is not the MONKEY.RSC this game knows: sha256 %s, expected %s", rsc_path, hex,
                 EXTRACT_RSC_SHA256);
        free(data);
        return false;
    }
    bool ok = extract_assets_from(data, size, out_dir, force, error, error_size);
    free(data);
    return ok;
}
