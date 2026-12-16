/* write.h: the assets folder's files, from MONKEY.RSC: what the former tools/extract_assets wrote, file for file. */
#ifndef SUPERKOF_EXTRACT_WRITE_H
#define SUPERKOF_EXTRACT_WRITE_H

#include <stdbool.h>

#include "extract/rsc.h"

/* Writes every file into root, a folder that exists and holds nothing but EXTRACT_MARKER. On failure the problem is in
 * rsc. */
bool write_assets(struct rsc *rsc, const char *root);

#endif
