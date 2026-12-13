/* image.h: PNG files as 8-bit images that share one palette. */
#ifndef SUPERKOF_RENDER_IMAGE_H
#define SUPERKOF_RENDER_IMAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "render/palette.h"

/* A rectangle of colour numbers inside an image that somebody else owns. */
struct image_view {
    const uint8_t *pixels;
    int stride, width, height;
};

struct image {
    uint8_t *pixels;
    int width, height;
};

/* Loads any PNG. Its colours are added to the palette; fully transparent pixels become COLOR_TRANSPARENT.
 * On failure returns false, fills error and leaves the image empty. */
bool image_load(struct image *image, const char *path, struct palette *palette, char *error, size_t error_size);

void image_free(struct image *image);

#endif
