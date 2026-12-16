/* sha256.h: SHA-256 (FIPS 180-4), to know MONKEY.RSC when we see it. */
#ifndef SUPERKOF_EXTRACT_SHA256_H
#define SUPERKOF_EXTRACT_SHA256_H

#include <stddef.h>
#include <stdint.h>

void sha256(const uint8_t *data, size_t size, uint8_t digest[32]);

/* The digest as 64 lower-case hex digits and a terminating zero. */
void sha256_hex(const uint8_t digest[32], char text[65]);

#endif
