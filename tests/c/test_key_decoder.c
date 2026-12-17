#include <string.h>

#include "check.h"
#include "host/dos/key_decoder.h"

static key_decoder_t decoder;

/* Sends the bytes, up to a 0 at the end, to a new decoder. The events must be "expected": a scan code for a press, with
 * 128 added for a release, as the keyboard itself has it; also up to a 0. */
static bool gives(const uint8_t *bytes, const uint8_t *expected)
{
    host_event_t event;

    memset(&decoder, 0, sizeof decoder);
    for (; *bytes != 0; bytes++) {
        key_decoder_byte(&decoder, *bytes);
    }
    while (key_decoder_take(&decoder, &event)) {
        uint8_t code = (uint8_t)(event.scan_code | (event.type == HOST_EVENT_KEY_UP ? 128 : 0));
        if (*expected == 0 || code != *expected) {
            return false;
        }

        expected++;
    }
    return *expected == 0;
}

#define BYTES(...) ((const uint8_t[]){__VA_ARGS__, 0})

static void test_plain_keys(void)
{
    CHECK(gives(BYTES(0x1E, 0x9E), BYTES(0x1E, 0x9E)));
    CHECK(gives(BYTES(0x1E, 0x1E, 0x1E, 0x9E), BYTES(0x1E, 0x9E)));
    CHECK(gives(BYTES(0x1E, 0x30, 0x9E, 0xB0), BYTES(0x1E, 0x30, 0x9E, 0xB0)));
    CHECK(gives(BYTES(0x2A, 0xAA), BYTES(0x2A, 0xAA)));
    CHECK(gives(BYTES(0x9E, 0x1E), BYTES(0x1E))); /* was held when the game began */
}

static void test_extended_keys(void)
{
    CHECK(gives(BYTES(0xE0, 0x4D, 0xE0, 0x4D, 0xE0, 0xCD), BYTES(0x4D, 0xCD)));
    /* Num Lock and Shift make the keyboard send shifts that nobody presses. */
    CHECK(gives(BYTES(0xE0, 0x2A, 0xE0, 0x4B, 0xE0, 0xCB, 0xE0, 0xAA), BYTES(0x4B, 0xCB)));
    CHECK(gives(BYTES(0x2A, 0xE0, 0xAA, 0xE0, 0x4B, 0xE0, 0xCB, 0xE0, 0x2A, 0xAA), BYTES(0x2A, 0x4B, 0xCB, 0xAA)));
    CHECK(gives(BYTES(0xE0, 0xB6, 0xE0, 0x4B, 0xE0, 0xCB, 0xE0, 0x36), BYTES(0x4B, 0xCB)));
    /* Both Ctrl keys are one to the game. */
    CHECK(gives(BYTES(0xE0, 0x1D, 0x1D, 0x9D, 0xE0, 0x9D), BYTES(0x1D, 0x9D)));
}

static void test_bytes_that_are_no_keys(void)
{
    CHECK(gives(BYTES(0xE1, 0x1D, 0x45, 0xE1, 0x9D, 0xC5, 0x1E), BYTES(0x1E))); /* Pause */
    CHECK(gives(BYTES(0xFA, 0x1E, 0xFE, 0x9E, 0xFF, 0x1E), BYTES(0x1E, 0x9E, 0x1E)));
    CHECK(gives(BYTES(0xE0, 0xFA, 0x1E), BYTES(0x1E)));
    memset(&decoder, 0, sizeof decoder);
    key_decoder_byte(&decoder, 0); /* the keyboard's own buffer ran over */
    key_decoder_byte(&decoder, 0x80);
    CHECK(decoder.added == 0);
}

/* Whatever is lost while the game does not listen: no key it heard of stays down. */
static void test_no_release_is_lost(void)
{
    host_event_t event;
    bool down[KEY_COUNT];
    int presses = 0;

    memset(&decoder, 0, sizeof decoder);
    memset(down, 0, sizeof down);
    for (int round = 0; round < 50; round++) {
        for (uint8_t key = 1; key <= 80; key++) {
            key_decoder_byte(&decoder, key);
        }
        for (uint8_t key = 1; key <= 80; key++) {
            key_decoder_byte(&decoder, (uint8_t)(key | 128));
        }
        if (round % 7 == 6) {
            while (key_decoder_take(&decoder, &event)) {
                CHECK(down[event.scan_code] == (event.type == HOST_EVENT_KEY_UP));
                down[event.scan_code] = event.type == HOST_EVENT_KEY_DOWN;
                presses += event.type == HOST_EVENT_KEY_DOWN;
            }
            for (int key = 0; key < KEY_COUNT; key++) {
                CHECK(!down[key]);
            }
        }
    }
    CHECK(presses >= 7 * 16);
}

int main(void)
{
    test_plain_keys();
    test_extended_keys();
    test_bytes_that_are_no_keys();
    test_no_release_is_lost();
    return check_result();
}
