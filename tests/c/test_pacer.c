#include "game/pacer.h"
#include "tests/c/check.h"

static struct pacer pacer;

/* A display that waits: now is always a refresh. Returns false if a picture stays up longer or shorter than others. */
static bool is_even(unsigned fps, unsigned refresh)
{
    unsigned wanted = refresh / fps;
    unsigned since = 0;
    bool first = true;

    pacer_start(&pacer, fps, refresh, 0);
    for (unsigned i = 0; i < refresh * 60; i++) {
        since++;
        if (pacer_is_due(&pacer, i * 1000 / refresh)) {
            if (!first && since != wanted) {
                return false;
            }
            first = false;
            since = 0;
        }
    }
    return pacer.refresh == refresh;
}

static void test_even_on_the_display(void)
{
    CHECK(is_even(30, 60));
    CHECK(is_even(60, 60));
    CHECK(is_even(60, 120));
    CHECK(is_even(30, 120));
    CHECK(is_even(48, 144));
    CHECK(is_even(10, 60));
}

static int count_on_display(unsigned fps, unsigned refresh, unsigned seconds)
{
    int count = 0;
    pacer_start(&pacer, fps, refresh, 0);
    for (unsigned i = 0; i < refresh * seconds; i++) {
        count += pacer_is_due(&pacer, i * 1000 / refresh);
    }
    return count;
}

static void test_uneven_rates_are_right_on_average(void)
{
    CHECK(count_on_display(45, 60, 10) >= 449 && count_on_display(45, 60, 10) <= 451);
    CHECK(count_on_display(60, 144, 10) >= 599 && count_on_display(60, 144, 10) <= 601);
}

static int count_by_timer(unsigned fps, uint32_t from, uint32_t ms)
{
    int count = 0;
    pacer_start(&pacer, fps, 0, from);
    for (uint32_t passed = 0; passed < ms;) {
        count += pacer_is_due(&pacer, from + passed);
        passed += pacer_sleep_ms(&pacer, from + passed);
    }
    return count;
}

static void test_timer(void)
{
    static const int rates[] = {10, 30, 60, 75, 144, 240, 500};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        int count = count_by_timer((unsigned)rates[i], 0, 10000);
        CHECK(count >= rates[i] * 10 - 1 && count <= rates[i] * 10 + 1);
        count = count_by_timer((unsigned)rates[i], UINT32_MAX - 5000, 10000); /* the clock wraps around */
        CHECK(count >= rates[i] * 10 - 1 && count <= rates[i] * 10 + 1);
    }
}

static void test_no_burst(void)
{
    pacer_start(&pacer, 30, 0, 0);
    CHECK(pacer_is_due(&pacer, 0) && !pacer_is_due(&pacer, 20));
    CHECK(pacer_is_due(&pacer, 5000) && !pacer_is_due(&pacer, 5001) && !pacer_is_due(&pacer, 5030));
    CHECK(pacer_is_due(&pacer, 5034));
}

/* The display is said to set the pace, but showing a picture returns at once. */
static void test_display_that_does_not_wait(void)
{
    int count = 0;
    pacer_start(&pacer, 30, 60, 0);
    for (uint32_t now = 0; now < 11000; now += pacer_sleep_ms(&pacer, now)) {
        bool due = pacer_is_due(&pacer, now);
        count += due && now >= 1000;
    }
    CHECK(count >= 299 && count <= 301);
}

int main(void)
{
    test_even_on_the_display();
    test_uneven_rates_are_right_on_average();
    test_timer();
    test_no_burst();
    test_display_that_does_not_wait();
    return check_result();
}
