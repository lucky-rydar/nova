// Standalone test, no server needed: tests/run.sh
// (.cxx on purpose: the core compiles every .cpp found in a module folder.)
#include "LandPolygon.h"
#include <cstdio>

using LandPlots::Contains;
using LandPlots::Polygon;

static int failures = 0;

#define CHECK(expr) do { if (!(expr)) { std::printf("FAIL line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    // Negative coordinates, like most of Elwynn Forest.
    Polygon const square = { { -100, 0 }, { -100, 100 }, { 0, 100 }, { 0, 0 } };
    CHECK(Contains(square, { -50, 50 }));
    CHECK(!Contains(square, { -101, 50 }));
    CHECK(!Contains(square, { -50, 101 }));
    CHECK(Contains(square, { -100, 50 }));   // edge
    CHECK(Contains(square, { 0, 0 }));       // vertex
    CHECK(!Contains(square, { 50, 0 }));     // on the line of an edge, outside it

    // Winding order must not matter.
    Polygon const reversed = { { 0, 0 }, { 0, 100 }, { -100, 100 }, { -100, 0 } };
    CHECK(Contains(reversed, { -50, 50 }));

    // Concave L shape: the notch is outside.
    Polygon const ell = { { 0, 0 }, { 0, 20 }, { 10, 20 }, { 10, 10 }, { 20, 10 }, { 20, 0 } };
    CHECK(Contains(ell, { 5, 15 }));
    CHECK(Contains(ell, { 15, 5 }));
    CHECK(!Contains(ell, { 15, 15 }));
    // A ray that passes exactly through a vertex is counted once.
    CHECK(Contains(ell, { 5, 10 }));
    CHECK(!Contains(ell, { -5, 10 }));

    // Degenerate input is never "inside".
    CHECK(!Contains(Polygon{}, { 0, 0 }));
    CHECK(!Contains(Polygon{ { 0, 0 }, { 10, 10 } }, { 5, 5 }));

    std::printf(failures ? "%d check(s) failed\n" : "all polygon checks passed\n", failures);
    return failures ? 1 : 0;
}
