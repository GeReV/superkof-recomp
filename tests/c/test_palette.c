#include "render/palette.h"
#include "tests/c/check.h"

static void test_starts_with_ega_colors(void)
{
    struct palette p;
    palette_init(&p);
    CHECK(p.count == 16);
    CHECK(p.rgb[6][0] == 170 && p.rgb[6][1] == 85 && p.rgb[6][2] == 0); /* EGA brown */
    CHECK(p.rgb[8][0] == 85 && p.rgb[8][1] == 85 && p.rgb[8][2] == 85);
    CHECK(palette_find_or_add(&p, 170, 85, 0) == 6);
}

static void test_adds_each_color_once(void)
{
    struct palette p;
    palette_init(&p);
    CHECK(palette_find_or_add(&p, 1, 2, 3) == 16);
    CHECK(palette_find_or_add(&p, 1, 2, 3) == 16);
    CHECK(p.count == 17);
}

static void test_refuses_a_256th_color(void)
{
    struct palette p;
    palette_init(&p);
    for (int i = EGA_COLOR_COUNT; i < COLOR_TRANSPARENT; i++) {
        CHECK(palette_find_or_add(&p, 1, 2, (uint8_t)i) == i);
    }
    CHECK(p.count == 255);
    CHECK(palette_find_or_add(&p, 9, 9, 9) == -1);
    CHECK(p.count == 255);
    CHECK(palette_find_or_add(&p, 1, 2, 16) == 16); /* known colours still resolve when full */
}

int main(void)
{
    test_starts_with_ega_colors();
    test_adds_each_color_once();
    test_refuses_a_256th_color();
    return check_result();
}
