#ifndef MOD_LAND_PLOTS_TEST_CHECK_H
#define MOD_LAND_PLOTS_TEST_CHECK_H

#include <cstdio>

static int failures = 0;

#define CHECK(expr) do { if (!(expr)) { std::printf("FAIL line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

inline int Report(char const* what)
{
    if (failures)
        std::printf("%s: %d check(s) failed\n", what, failures);
    else
        std::printf("all %s checks passed\n", what);

    return failures ? 1 : 0;
}

#endif
