// Standalone test, no server needed: tests/run.sh
// (.cxx on purpose: the core compiles every .cpp found in a module folder.)
#include "LandPolygon.h"
#include "check.h"

using LandPlots::Contains;
using LandPlots::Polygon;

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

    using LandPlots::Area;
    using LandPlots::IsSimple;
    using LandPlots::Overlaps;
    using LandPlots::Perimeter;
    using LandPlots::SegmentsIntersect;

    CHECK(SegmentsIntersect({ 0, 0 }, { 10, 10 }, { 0, 10 }, { 10, 0 }));
    CHECK(SegmentsIntersect({ 0, 0 }, { 10, 0 }, { 5, 0 }, { 5, 5 }));    // touching
    CHECK(SegmentsIntersect({ 0, 0 }, { 10, 0 }, { 5, 0 }, { 15, 0 }));   // collinear overlap
    CHECK(!SegmentsIntersect({ 0, 0 }, { 10, 0 }, { 11, 0 }, { 15, 0 }));
    CHECK(!SegmentsIntersect({ 0, 0 }, { 10, 0 }, { 0, 1 }, { 10, 1 }));

    CHECK(Area(square) == 10000);
    CHECK(Area(reversed) == 10000);
    CHECK(Area(ell) == 300);
    CHECK(Perimeter(square) == 400);

    CHECK(IsSimple(square));
    CHECK(IsSimple(ell));
    CHECK(!IsSimple(Polygon{ { 0, 0 }, { 10, 10 }, { 10, 0 }, { 0, 10 } }));             // bow tie
    CHECK(!IsSimple(Polygon{ { 0, 0 }, { 10, 0 }, { 5, 0 } }));                          // folds back
    CHECK(!IsSimple(Polygon{ { 0, 0 }, { 10, 0 }, { 10, 10 }, { 5, 0 }, { 0, 10 } }));   // vertex on an edge
    CHECK(!IsSimple(Polygon{ { 0, 0 }, { 10, 0 }, { 10, 0 }, { 0, 10 } }));              // repeated point
    CHECK(!IsSimple(Polygon{ { 0, 0 }, { 10, 0 } }));

    CHECK(Overlaps(square, { { -50, 50 }, { -50, 150 }, { 50, 150 }, { 50, 50 } }));     // crossing
    CHECK(Overlaps(square, { { -60, 40 }, { -60, 60 }, { -40, 60 }, { -40, 40 } }));     // inside
    CHECK(Overlaps({ { -60, 40 }, { -60, 60 }, { -40, 60 }, { -40, 40 } }, square));     // around
    CHECK(Overlaps(square, square));
    CHECK(Overlaps(square, { { 0, 0 }, { 0, 100 }, { 50, 100 }, { 50, 0 } }));           // shared edge
    CHECK(!Overlaps(square, { { 1, 0 }, { 1, 100 }, { 50, 100 }, { 50, 0 } }));
    CHECK(!Overlaps(ell, { { 12, 12 }, { 12, 20 }, { 20, 20 }, { 20, 12 } }));           // in the notch

    return Report("polygon");
}
