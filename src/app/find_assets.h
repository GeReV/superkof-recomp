/* find_assets.h: where the programs look for the extracted art, and for the MONKEY.RSC to extract it from. */
#ifndef SUPERKOF_APP_FIND_ASSETS_H
#define SUPERKOF_APP_FIND_ASSETS_H

#include <stdbool.h>
#include <stddef.h>

/* Looks for the assets folder in the current folder, beside the program, and up to two folders above the program, which
 * is where it is for build/ and build/Release/. If there is none, extracts it from the MONKEY.RSC that find_rsc finds,
 * into that RSC's folder. If there is neither, or extracting fails, tells the user and returns NULL. */
const char *find_assets(void);

/* Looks in the same folders, in the same order, for MONKEY.RSC or monkey.rsc, there or in its orig/. Fills rsc and the
 * assets folder that belongs to it, in the folder where it was found. */
bool find_rsc(char *rsc, size_t rsc_size, char *assets, size_t assets_size);

/* Where the assets of an RSC go: beside it, or beside the orig/ folder it is in. */
void assets_folder_for(const char *rsc_path, char *assets, size_t size);

#endif
