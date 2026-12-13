#include "render/image.h"

#include <stdio.h>
#include <stdlib.h>

#define STBI_ONLY_PNG
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#include "third_party/stb/stb_image.h"

enum { ALPHA_CLEAR = 0, ALPHA_SOLID = 255 };

/* Converts RGBA pixels to colour numbers. Returns NULL on success, else what is wrong. */
static const char *convert_pixels(uint8_t *out, const uint8_t *rgba, size_t count, struct palette *palette)
{
    const uint8_t *last = NULL; /* neighbours are usually equal: skip the palette search */
    for (size_t i = 0; i < count; i++) {
        const uint8_t *pixel = rgba + i * 4;
        if (pixel[3] == ALPHA_CLEAR) {
            out[i] = COLOR_TRANSPARENT;
            continue;
        }
        if (pixel[3] != ALPHA_SOLID) {
            return "has partly transparent pixels; use only fully opaque or fully transparent ones";
        }
        if (last != NULL && pixel[0] == last[0] && pixel[1] == last[1] && pixel[2] == last[2]) {
            out[i] = out[(size_t)(last - rgba) / 4];
            continue;
        }
        int color = palette_find_or_add(palette, pixel[0], pixel[1], pixel[2]);
        if (color < 0) {
            return "takes the art over the limit of 255 different colours in all images together";
        }
        out[i] = (uint8_t)color;
        last = pixel;
    }
    return NULL;
}

bool image_load(struct image *image, const char *path, struct palette *palette, char *error, size_t error_size)
{
    image->pixels = NULL;
    image->width = 0;
    image->height = 0;

    int width, height, channels;
    uint8_t *rgba = stbi_load(path, &width, &height, &channels, 4);
    if (rgba == NULL) {
        snprintf(error, error_size, "%s: cannot load this PNG (%s)", path, stbi_failure_reason());
        return false;
    }

    size_t count = (size_t)width * (size_t)height;
    uint8_t *pixels = malloc(count);
    const char *problem = pixels == NULL ? "out of memory" : convert_pixels(pixels, rgba, count, palette);
    stbi_image_free(rgba);
    if (problem != NULL) {
        snprintf(error, error_size, "%s: %s", path, problem);
        free(pixels);
        return false;
    }

    image->pixels = pixels;
    image->width = width;
    image->height = height;
    return true;
}

void image_free(struct image *image)
{
    free(image->pixels);
    image->pixels = NULL;
    image->width = 0;
    image->height = 0;
}
