/* test_sha256: the standard test vectors of FIPS 180-4. */
#include <stdlib.h>
#include <string.h>

#include "extract/sha256.h"
#include "tests/c/check.h"

static void check_digest(const char *input, size_t size, const char *expected)
{
    uint8_t digest[32];
    char text[65];

    sha256((const uint8_t *)input, size, digest);
    sha256_hex(digest, text);
    CHECK(strcmp(text, expected) == 0);
    if (strcmp(text, expected) != 0) {
        fprintf(stderr, "    got      %s\n    expected %s\n", text, expected);
    }
}

int main(void)
{
    enum {
        MILLION = 1000000
    };

    char *many = malloc(MILLION);

    check_digest("", 0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    check_digest("abc", 3, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    check_digest("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56,
                 "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    CHECK(many != NULL);
    if (many != NULL) {
        memset(many, 'a', MILLION);
        /* Where the padding needs a second block, and around a whole block. */
        check_digest(many, 55, "9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318");
        check_digest(many, 63, "7d3e74a05d7db15bce4ad9ec0658ea98e3f06eeecf16b4c6fff2da457ddc2f34");
        check_digest(many, 64, "ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb");
        check_digest(many, 65, "635361c48bb9eab14198e76ea8ab7f1a41685d6ad62aa9146d301d4f17eb0ae0");
        check_digest(many, MILLION, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
        free(many);
    }
    return check_result();
}
