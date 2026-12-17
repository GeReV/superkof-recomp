#include "extract/extract.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "extract/rsc.h"
#include "extract/sha256.h"
#include "extract/write.h"
#include "host/files.h"

enum {
    MAX_PATH_LENGTH = 512
};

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

static bool join(char *path, size_t size, const char *folder, const char *name)
{
    int length = snprintf(path, size, "%s/%s", folder, name);

    return length > 0 && (size_t)length < size;
}

/* Folders this program makes, <out>.new and <out>.old, carry EXTRACT_MARKER while they exist. Only those are removed or
 * moved back: a player may well keep a copy of their own under either name. */
static bool is_ours(const char *folder)
{
    char marker[MAX_PATH_LENGTH];

    return files_kind(folder) == FILE_KIND_DIRECTORY && join(marker, sizeof marker, folder, EXTRACT_MARKER) &&
           files_kind(marker) == FILE_KIND_FILE;
}

static bool mark(const char *folder)
{
    char marker[MAX_PATH_LENGTH];

    if (!join(marker, sizeof marker, folder, EXTRACT_MARKER)) {
        return false;
    }

    FILE *file = fopen(marker, "wb");
    if (file == NULL) {
        return false;
    }

    fputs("superkof --extract made this folder while it worked; it may be deleted.\n", file);
    return fclose(file) == 0;
}

static void unmark(const char *folder)
{
    char marker[MAX_PATH_LENGTH];

    if (join(marker, sizeof marker, folder, EXTRACT_MARKER)) {
        remove(marker);
    }
}

/* A run that was stopped part way may have moved the old folder to <out>.old and not yet put the new one in its
 * place: it goes back. Or it may have left its mark in <out> itself. */
static bool restore(const char *out, const char *old, char *error, size_t error_size)
{
    if (files_kind(out) == FILE_KIND_NONE && is_ours(old) && has_manifest(old)) {
        if (rename(old, out) != 0) {
            snprintf(error, error_size, "cannot move %s back to %s", old, out);
            return false;
        }
    }
    if (files_kind(out) == FILE_KIND_DIRECTORY) {
        unmark(out);
    }
    return true;
}

/* Clears the way for a work folder: ours goes, an empty one too; anything else is the player's. */
static bool clear_work_folder(const char *folder, char *error, size_t error_size)
{
    if (files_kind(folder) == FILE_KIND_NONE) {
        return true;
    }
    if (is_ours(folder) || (files_kind(folder) == FILE_KIND_DIRECTORY && files_directory_is_empty(folder))) {
        if (!files_remove_tree(folder)) {
            snprintf(error, error_size, "cannot remove %s, left from an earlier run; please delete it", folder);
            return false;
        }
        return true;
    }
    snprintf(error, error_size, "%s is in the way: the game needs that name while it extracts; move or rename it",
             folder);
    return false;
}

/* Puts fresh in the place of out, keeping the old folder until the new one is there. */
static bool swap_in(const char *out, const char *fresh, const char *old, char *error, size_t error_size)
{
    bool had_old = files_kind(out) != FILE_KIND_NONE;

    if (had_old && (!mark(out) || rename(out, old) != 0)) {
        unmark(out);
        snprintf(error, error_size, "cannot move %s aside", out);
        return false;
    }
    if (rename(fresh, out) != 0) {
        snprintf(error, error_size, "cannot rename %s to %s", fresh, out);
        if (had_old && rename(old, out) == 0) {
            unmark(out);
        }
        return false;
    }
    unmark(out);
    if (had_old) {
        files_remove_tree(old); /* the art is in place; what is left of the old folder goes on the next run */
    }
    return true;
}

bool extract_assets_from(const uint8_t *data,
                         size_t size,
                         const char *out_dir,
                         bool force,
                         char *error,
                         size_t error_size)
{
    char out[MAX_PATH_LENGTH], fresh[MAX_PATH_LENGTH], old[MAX_PATH_LENGTH];
    size_t out_length = strlen(out_dir);

    /* "assets/" is "assets": tab completion adds the separator. */
    while (out_length > 1 && (out_dir[out_length - 1] == '/' || out_dir[out_length - 1] == '\\')) {
        out_length--;
    }
    if (out_length + sizeof ".new" > MAX_PATH_LENGTH) {
        snprintf(error, error_size, "%s: the path is too long", out_dir);
        return false;
    }
    memcpy(out, out_dir, out_length);
    out[out_length] = '\0';
    snprintf(fresh, sizeof fresh, "%s.new", out);
    snprintf(old, sizeof old, "%s.old", out);

    /* Nothing is removed before check_output has had its say. */
    if (!restore(out, old, error, error_size) || !check_output(out, force, error, error_size) ||
        !clear_work_folder(fresh, error, error_size)) {
        return false;
    }
    if (files_kind(out) != FILE_KIND_NONE && !clear_work_folder(old, error, error_size)) {
        return false;
    }
    if (is_ours(old) && !files_remove_tree(old)) { /* not needed now, but ours */
        snprintf(error, error_size, "cannot remove %s, left from an earlier run; please delete it", old);
        return false;
    }
    if (!files_make_directory(fresh) || !mark(fresh)) {
        files_remove_tree(fresh);
        snprintf(error, error_size, "cannot write %s: cannot make %s", out, fresh);
        return false;
    }
    rsc_t rsc;
    rsc.data = data;
    rsc.size = size;
    rsc.error = error;
    rsc.error_size = error_size;
    rsc.failed = false;
    if (!write_assets(&rsc, fresh)) {
        files_remove_tree(fresh);
        return false;
    }
    if (!swap_in(out, fresh, old, error, error_size)) {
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
