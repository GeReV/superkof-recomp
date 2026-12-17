#include "host/sdl/scan_codes.h"
#include "tests/c/check.h"

/* Scan codes 1 to 83 in the order of ScanToAscii in KBD.PAS. */
static void test_typing_keys(void)
{
    static const struct {
        int first;
        const char *keys;
    } rows[] = {{2, "1234567890-="}, {16, "qwertyuiop[]"}, {30, "asdfghjkl;'`"}, {43, "\\zxcvbnm,./"}};

    /* clang-format off */
    static const struct {
        char key;
        SDL_Scancode code;
    } punctuation[] = {
        {'-', SDL_SCANCODE_MINUS}, {'=', SDL_SCANCODE_EQUALS}, {'[', SDL_SCANCODE_LEFTBRACKET},
        {']', SDL_SCANCODE_RIGHTBRACKET}, {';', SDL_SCANCODE_SEMICOLON}, {'\'', SDL_SCANCODE_APOSTROPHE},
        {'`', SDL_SCANCODE_GRAVE}, {'\\', SDL_SCANCODE_BACKSLASH}, {',', SDL_SCANCODE_COMMA},
        {'.', SDL_SCANCODE_PERIOD}, {'/', SDL_SCANCODE_SLASH}, {'0', SDL_SCANCODE_0},
    };

    /* clang-format on */
    for (size_t row = 0; row < sizeof rows / sizeof rows[0]; row++) {
        for (int i = 0; rows[row].keys[i] != '\0'; i++) {
            char key = rows[row].keys[i];
            int code = SDL_SCANCODE_UNKNOWN;
            if (key >= 'a' && key <= 'z') {
                code = SDL_SCANCODE_A + (key - 'a');
            } else if (key >= '1' && key <= '9') {
                code = SDL_SCANCODE_1 + (key - '1');
            }
            for (size_t p = 0; p < sizeof punctuation / sizeof punctuation[0]; p++) {
                if (punctuation[p].key == key) {
                    code = punctuation[p].code;
                }
            }
            CHECK(code != SDL_SCANCODE_UNKNOWN);
            CHECK(scan_code_from_sdl((SDL_Scancode)code) == rows[row].first + i);
        }
    }
}

static void test_game_keys(void)
{
    CHECK(scan_code_from_sdl(SDL_SCANCODE_ESCAPE) == 1);
    CHECK(scan_code_from_sdl(SDL_SCANCODE_Q) == 16);
    CHECK(scan_code_from_sdl(SDL_SCANCODE_RETURN) == 28);
    CHECK(scan_code_from_sdl(SDL_SCANCODE_LCTRL) == 29 && scan_code_from_sdl(SDL_SCANCODE_RCTRL) == 29);
    CHECK(scan_code_from_sdl(SDL_SCANCODE_M) == 50);
    CHECK(scan_code_from_sdl(SDL_SCANCODE_SPACE) == 57);
    CHECK(scan_code_from_sdl(SDL_SCANCODE_F1) == 59 && scan_code_from_sdl(SDL_SCANCODE_F10) == 68);
    CHECK(scan_code_from_sdl(SDL_SCANCODE_UP) == 72 && scan_code_from_sdl(SDL_SCANCODE_KP_8) == 72);
    CHECK(scan_code_from_sdl(SDL_SCANCODE_LEFT) == 75 && scan_code_from_sdl(SDL_SCANCODE_RIGHT) == 77);
    CHECK(scan_code_from_sdl(SDL_SCANCODE_KP_5) == 76 && scan_code_from_sdl(SDL_SCANCODE_DOWN) == 80);
}

static void test_keys_the_pc_lacked(void)
{
    CHECK(scan_code_from_sdl(SDL_SCANCODE_F11) == 0);
    CHECK(scan_code_from_sdl(SDL_SCANCODE_LGUI) == 0);
    CHECK(scan_code_from_sdl(SDL_SCANCODE_UNKNOWN) == 0);
    for (int code = 0; code < SDL_SCANCODE_COUNT; code++) {
        /* NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange): every code, named or not, is the test */
        CHECK(scan_code_from_sdl((SDL_Scancode)code) <= 83);
    }
}

int main(void)
{
    test_typing_keys();
    test_game_keys();
    test_keys_the_pc_lacked();
    return check_result();
}
