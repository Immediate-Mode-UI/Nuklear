/* Regression test for nk_strtoi() signed overflow (issue #1017). */
#include <stdio.h>

#define NK_INCLUDE_FIXED_TYPES
#define NK_IMPLEMENTATION
#include "nuklear.h"

#define NK_SINT_MAX_EXPECT 2147483647
#define NK_SINT_MIN_EXPECT (-2147483647 - 1)

static int
check(const char *input, int expect, const char *label)
{
    int got = nk_strtoi(input, 0);
    if (got != expect) {
        fprintf(stderr, "FAIL %s: nk_strtoi(\"%s\") = %d, expected %d\n",
            label, input, got, expect);
        return 1;
    }
    return 0;
}

int
main(void)
{
    int failures = 0;

    failures += check("2147483647", NK_SINT_MAX_EXPECT, "INT_MAX string");
    failures += check("2147483648", NK_SINT_MAX_EXPECT, "INT_MAX+1 clamp");
    failures += check("3000000000", NK_SINT_MAX_EXPECT, "large positive clamp");
    failures += check("-2147483648", NK_SINT_MIN_EXPECT, "INT_MIN string");
    failures += check("-2147483649", NK_SINT_MIN_EXPECT, "below INT_MIN clamp");
    failures += check("42", 42, "small positive");
    failures += check("-42", -42, "small negative");

    if (failures)
        fprintf(stderr, "%d test(s) failed\n", failures);
    else
        printf("all nk_strtoi overflow tests passed (%d cases)\n", 7);
    return failures ? 1 : 0;
}