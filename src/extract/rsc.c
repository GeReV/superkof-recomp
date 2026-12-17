#include "extract/rsc.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

enum {
    MAX_WIDTH_BYTES = 40,
    MAX_ROWS = 200,
    MAX_PLANE = MAX_WIDTH_BYTES * MAX_ROWS,
    ALL_ZEROS = 0,
    ALL_ONES = 255
};

/* clang-format off */
static const uint8_t ega[16][3] = {{0, 0, 0},      {0, 0, 170},    {0, 170, 0},    {0, 170, 170},
                                   {170, 0, 0},    {170, 0, 170},  {170, 85, 0},   {170, 170, 170},
                                   {85, 85, 85},   {85, 85, 255},  {85, 255, 85},  {85, 255, 255},
                                   {255, 85, 85},  {255, 85, 255}, {255, 255, 85}, {255, 255, 255}};
/* clang-format on */

static uint8_t zeros[MAX_PLANE];
static uint8_t ones[MAX_PLANE];

void rsc_fail(rsc_t *rsc, const char *format, ...)
{
    va_list arguments;

    if (rsc->failed) {
        return; /* the first problem is the one to tell */
    }
    rsc->failed = true;
    va_start(arguments, format);
    vsnprintf(rsc->error, rsc->error_size, format, arguments);
    va_end(arguments);
}

const uint8_t *rsc_take(rsc_t *rsc, size_t offset, size_t size, const char *what)
{
    if (offset > rsc->size || size > rsc->size - offset) {
        rsc_fail(rsc, "%s: %lu bytes at 0x%lx run past the end of the file", what, (unsigned long)size,
                 (unsigned long)offset);
        return NULL;
    }
    return rsc->data + offset;
}

bool rsc_planar(rsc_t *rsc, size_t offset, int width_bytes, int rows, const char *what, planar_image_t *image)
{
    size_t size = (size_t)width_bytes * (size_t)rows;
    const uint8_t *body = rsc_take(rsc, offset, size * 4, what);

    if (body == NULL) {
        return false;
    }
    image->width_bytes = width_bytes;
    image->rows = rows;
    for (int p = 0; p < 4; p++) {
        image->planes[p] = body + size * (size_t)p;
    }
    image->mask = NULL;
    return true;
}

bool rsc_masked(rsc_t *rsc, size_t offset, const char *what, planar_image_t *image, size_t *next)
{
    const uint8_t *header = rsc_take(rsc, offset, 4, what);

    if (header == NULL) {
        return false;
    }
    int width_bytes = header[0] | header[1] << 8;
    int rows = header[2] | header[3] << 8;
    if (width_bytes <= 0 || width_bytes > MAX_WIDTH_BYTES || rows <= 0 || rows > MAX_ROWS) {
        rsc_fail(rsc, "%s: implausible size %d bytes x %d rows", what, width_bytes, rows);
        return false;
    }
    size_t size = (size_t)width_bytes * (size_t)rows;
    const uint8_t *mask = rsc_take(rsc, offset + 4, size, what);
    if (mask == NULL || !rsc_planar(rsc, offset + 4 + size, width_bytes, rows, what, image)) {
        return false;
    }
    image->mask = mask;
    *next = offset + 4 + size * 5;
    return true;
}

bool rsc_check_end(rsc_t *rsc, const char *what, size_t end, size_t expected)
{
    if (end != expected) {
        rsc_fail(rsc, "%s end at 0x%lx, expected 0x%lx", what, (unsigned long)end, (unsigned long)expected);
        return false;
    }
    return true;
}

planar_image_t planar_recoloured(const planar_image_t *source, const uint8_t select[4])
{
    static bool ones_ready = false;
    planar_image_t copy = *source;

    if (!ones_ready) {
        memset(ones, 0xFF, sizeof ones);
        ones_ready = true;
    }
    for (int p = 0; p < 4; p++) {
        if (select[p] == ALL_ZEROS) {
            copy.planes[p] = zeros;
        } else if (select[p] == ALL_ONES) {
            copy.planes[p] = ones;
        } else {
            copy.planes[p] = source->planes[select[p] - 1];
        }
    }
    return copy;
}

/* Image.rgba_rows of the former tools/extract_assets. */
void planar_to_rgba(const planar_image_t *image, uint8_t *sheet, size_t stride, int x)
{
    int width = image->width_bytes * 8;

    for (int y = 0; y < image->rows; y++) {
        uint8_t *out = sheet + (size_t)y * stride + (size_t)x * 4;
        for (int column = 0; column < width; column++, out += 4) {
            size_t at = (size_t)y * (size_t)image->width_bytes + (size_t)(column / 8);
            int shift = 7 - column % 8;
            if (image->mask != NULL && !(image->mask[at] >> shift & 1)) {
                out[0] = out[1] = out[2] = out[3] = 0;
                continue;
            }
            int colour = 0;
            for (int p = 0; p < 4; p++) {
                colour |= (image->planes[p][at] >> shift & 1) << p;
            }
            out[0] = ega[colour][0];
            out[1] = ega[colour][1];
            out[2] = ega[colour][2];
            out[3] = 255;
        }
    }
}
