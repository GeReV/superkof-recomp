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

/* Pictures in ten seconds where showing one takes work_ms and then waits for the display, or does not wait. */
static int count_rounds(unsigned real, unsigned work_ms, uint32_t *now)
{
    int count = 0;
    uint32_t from = *now;

    while (*now - from < 11000) {
        bool due = pacer_is_due(&pacer, *now);
        count += due && *now - from >= 1000;
        *now += work_ms;
        if (real > 0) {
            *now = ((*now * real / 1000 + 1) * 1000 + real - 1) / real;
        }
        *now += pacer_sleep_ms(&pacer, *now);
    }
    return count;
}

static int count_with(unsigned fps, unsigned told, unsigned real, unsigned work_ms)
{
    uint32_t now = 0;
    pacer_start(&pacer, fps, told, now);
    return count_rounds(real, work_ms, &now);
}

/* The display is said to set the pace, but showing a picture returns at once. */
static void test_display_that_does_not_wait(void)
{
    CHECK(count_with(30, 60, 0, 0) >= 290 && count_with(30, 60, 0, 0) <= 320);
    CHECK(count_with(60, 60, 0, 0) >= 580 && count_with(60, 60, 0, 0) <= 640);
}

static void test_slow_pictures(void)
{
    CHECK(count_with(60, 60, 60, 8) >= 590);
    CHECK(count_with(60, 60, 60, 12) >= 590);
    CHECK(count_with(144, 144, 144, 4) >= 1400);
    CHECK(count_with(30, 60, 60, 20) >= 290);
    CHECK(count_with(60, 144, 60, 0) >= 590); /* the window is on another display */
}

/* A minimised window may stop waiting for a while. */
static void test_even_again_after_not_waiting(void)
{
    uint32_t now = 0;
    uint32_t last = 0;
    int uneven = 0;

    pacer_start(&pacer, 30, 60, now);
    count_rounds(0, 0, &now);
    count_rounds(60, 0, &now);
    for (int i = 0; i < 600; i++) {
        bool due = pacer_is_due(&pacer, now);
        now = ((now * 60 / 1000 + 1) * 1000 + 59) / 60;
        if (due) {
            uneven += last != 0 && (now - last < 32 || now - last > 35);
            last = now;
        }
        now += pacer_sleep_ms(&pacer, now);
    }
    CHECK(uneven == 0);
}

int main(void)
{
    test_even_on_the_display();
    test_uneven_rates_are_right_on_average();
    test_timer();
    test_no_burst();
    test_display_that_does_not_wait();
    test_slow_pictures();
    test_even_again_after_not_waiting();
    return check_result();
}
