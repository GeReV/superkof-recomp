/* image.h: PNG files as 8-bit images that share one palette. */
#ifndef SUPERKOF_RENDER_IMAGE_H
#define SUPERKOF_RENDER_IMAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "render/palette.h"

/* A rectangle of colour numbers inside an image that somebody else owns. */
typedef struct image_view {
    const uint8_t *pixels;
    int stride, width, height;
} image_view_t;

typedef struct image {
    uint8_t *pixels;
    int width, height;
} image_t;

/* Loads any PNG. Its colours are added to the palette; fully transparent pixels become COLOR_TRANSPARENT.
 * On failure returns false, fills error and leaves the image empty. */
bool image_load(image_t *image, const char *path, palette_t *palette, char *error, size_t error_size);

void image_free(image_t *image);

#endif
