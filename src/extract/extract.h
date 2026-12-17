/* extract.h: turns your MONKEY.RSC into the assets folder the game loads. */
#ifndef SUPERKOF_EXTRACT_EXTRACT_H
#define SUPERKOF_EXTRACT_EXTRACT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EXTRACT_RSC_SHA256 "1f4cd6138edd51f6a53f088ee43038a800698c2f44cc5c5b4fe2a198e0b2f58f"

/* The file that marks <out>.new and <out>.old as made by the extractor, so they may be removed or moved back. */
#define EXTRACT_MARKER "superkof.tmp"

/* Reads rsc_path and writes the assets folder out_dir. An existing assets folder is replaced only with force, any
 * other non-empty folder never. On failure fills error and leaves no new files behind. */
bool extract_assets(const char *rsc_path, const char *out_dir, bool force, char *error, size_t error_size);

/* The same from bytes already read, without the sha256 check: for tests with small made-up files. */
bool extract_assets_from(const uint8_t *rsc,
                         size_t size,
                         const char *out_dir,
                         bool force,
                         char *error,
                         size_t error_size);

#endif
