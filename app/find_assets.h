/* find_assets.h: where the programs look for the extracted art. */
#ifndef SUPERKOF_APP_FIND_ASSETS_H
#define SUPERKOF_APP_FIND_ASSETS_H

/* Looks for the assets folder in the current folder, beside the program, and up to two folders above the program, which
 * is where it is for build/ and build/Release/. If there is none, tells the user and returns NULL. */
const char *find_assets(void);

#endif
