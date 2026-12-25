// Standalone test, no server needed: tests/run.sh
#include "PlaceableGeometry.h"
#include "check.h"

using namespace LandPlots;

int main()
{
    Polygon const square = { { 0, 0 }, { 20, 0 }, { 20, 20 }, { 0, 20 } };
    CHECK(ContainsCircle(square, { 10, 10 }, 5));
    CHECK(ContainsCircle(square, { 5, 10 }, 5));         // touching
    CHECK(!ContainsCircle(square, { 4, 10 }, 5));        // crosses an edge
    CHECK(!ContainsCircle(square, { 25, 10 }, 1));       // outside
    CHECK(!ContainsCircle(square, { 10, 10 }, 11));      // bigger than the plot

    // The notch of a concave plot cuts into a circle whose center is inside.
    Polygon const notched = { { 0, 0 }, { 20, 0 }, { 20, 20 }, { 11, 20 }, { 10, 8 }, { 9, 20 }, { 0, 20 } };
    CHECK(!ContainsCircle(notched, { 10, 5 }, 4));
    CHECK(ContainsCircle(notched, { 10, 5 }, 2));

    CHECK(DistanceToSegment({ 3, 4 }, { 0, 0 }, { 0, 0 }) == 5);
    CHECK(WrapAngle(-1.0f) > 5.28f && WrapAngle(-1.0f) < 5.29f);
    CHECK(WrapAngle(7.0f) > 0.71f && WrapAngle(7.0f) < 0.72f);
    CHECK(WrapAngle(0.0f) == 0.0f);

    // Facing north (+x), left is +y.
    Point const north = Offset({ 10, 10 }, 0, 2, 1);
    CHECK(std::abs(north.x - 12) < 1e-6 && std::abs(north.y - 11) < 1e-6);
    // Facing +y, ahead is +y and left is -x.
    Point const turned = Offset({ 10, 10 }, 1.5707963, 2, 1);
    CHECK(std::abs(turned.x - 9) < 1e-6 && std::abs(turned.y - 12) < 1e-6);

    return Report("placeable");
}
