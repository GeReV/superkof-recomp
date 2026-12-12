/* check.h: the smallest test support that works on every compiler we target. */
#ifndef SUPERKOF_TESTS_CHECK_H
#define SUPERKOF_TESTS_CHECK_H

#include <stdio.h>
#include <string.h>

static int check_failures = 0;

static void check_report(int ok, const char *file, int line, const char *text)
{
    if (!ok) {
        fprintf(stderr, "%s:%d: failed: %s\n", file, line, text);
        check_failures++;
    }
}

static int check_result(void)
{
    return check_failures == 0 ? 0 : 1;
}

#define CHECK(cond) check_report((cond) ? 1 : 0, __FILE__, __LINE__, #cond)

#define CHECK_STR_CONTAINS(text, part)                                                              \
    do {                                                                                            \
        check_report(strstr((text), (part)) != NULL, __FILE__, __LINE__, #text " contains " #part); \
        if (strstr((text), (part)) == NULL) {                                                       \
            fprintf(stderr, "    text: \"%s\"\n    part: \"%s\"\n", (text), (part));                \
        }                                                                                           \
    } while (0)

#endif
