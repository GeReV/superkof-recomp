/* rsc.h: reading MONKEY.RSC's planar EGA images, with every size and bound checked. */
#ifndef SUPERKOF_EXTRACT_RSC_H
#define SUPERKOF_EXTRACT_RSC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* An image in the file: 4 colour planes and an optional mask, where a set bit is drawn. The pointers point into the
 * file, or at planes of all zeros or all ones. */
struct planar_image {
    int width_bytes;
    int rows;
    const uint8_t *planes[4];
    const uint8_t *mask;
};

/* The file, and the first problem found in it. */
struct rsc {
    const uint8_t *data;
    size_t size;
    char *error;
    size_t error_size;
    bool failed;
};

/* size bytes at offset, or NULL after recording the problem. */
const uint8_t *rsc_take(struct rsc *rsc, size_t offset, size_t size, const char *what);

/* An image without a mask: 4 planes, one after the other, from offset. */
bool rsc_planar(struct rsc *rsc, size_t offset, int width_bytes, int rows, const char *what,
                struct planar_image *image);

/* A {width, rows, mask, 4 planes} record; next is the offset after it. */
bool rsc_masked(struct rsc *rsc, size_t offset, const char *what, struct planar_image *image, size_t *next);

/* Records "WHAT end at 0x..., expected 0x..." unless end == expected. */
bool rsc_check_end(struct rsc *rsc, const char *what, size_t end, size_t expected);

void rsc_fail(struct rsc *rsc, const char *format, ...);

/* A copy whose plane p is the source's plane select[p] (1..4); 0 means all zeros and 255 all ones. */
struct planar_image planar_recoloured(const struct planar_image *source, const uint8_t select[4]);

/* Writes the image as RGBA into a sheet `stride` bytes wide, at pixel x, row 0. Masked-out pixels are transparent. */
void planar_to_rgba(const struct planar_image *image, uint8_t *sheet, size_t stride, int x);

#endif
