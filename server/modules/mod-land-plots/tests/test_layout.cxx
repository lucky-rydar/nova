// Standalone test, no server needed: tests/run.sh
#include "LandPlotLayout.h"
#include "check.h"
#include <cmath>

using namespace LandPlots;

static bool Near(Point const& p, double x, double y)
{
    return std::fabs(p.x - x) < 0.051 && std::fabs(p.y - y) < 0.051;
}

int main()
{
    // Expected values are what the previous SQL generator placed for these two plots.
    Polygon const road = { { -9465, 165 }, { -9305, 175 }, { -9330, 320 }, { -9440, 320 } };
    std::vector<Beacon> const a = BoundaryBeacons(road, true);
    CHECK(a.size() == 106);
    CHECK(Near(a[0].pos, -9465, 165) && a[0].target == 1);
    CHECK(Near(a[1].pos, -9457, 165.5));
    CHECK(Near(a[20].pos, -9305, 175));
    CHECK(Near(a[21].pos, -9306.4, 183.1));
    CHECK(a[71].target == 0);
    CHECK(Near(a[72].pos, -9449.2, 170) && a[72].target == 2);    // first tick
    CHECK(Near(a[105].pos, -9458.6, 179.8) && a[105].target == 70);

    Polygon const meadow = { { -9450, 335 }, { -9300, 335 }, { -9300, 415 }, { -9375, 415 }, { -9375, 495 },
        { -9450, 495 } };
    std::vector<Beacon> const b = BoundaryBeacons(meadow, true);
    // The generator also had a tick from the first corner running along the edge itself.
    CHECK(b.size() == 114);
    CHECK(b[76].target == 0);
    CHECK(Near(b[77].pos, -9434.2, 339) && b[77].target == 2);
    CHECK(Near(b[113].pos, -9446, 343) && b[113].target == 76);

    for (std::size_t i = 77; i < b.size(); ++i)
        CHECK(Contains(meadow, b[i].pos));

    // A draft that cannot be closed yet: a line with no ticks, the last beacon has no beam.
    std::vector<Beacon> const line = BoundaryBeacons({ { 0, 0 }, { 16, 0 } }, false);
    CHECK(line.size() == 3);
    CHECK(line[0].target == 1 && line[1].target == 2 && line[2].target == -1);
    CHECK(Near(line[2].pos, 16, 0));
    CHECK(BoundaryBeacons({ { 5, 5 } }, false).size() == 1);
    CHECK(BoundaryBeacons({}, false).empty());

    // The sign stands inside the plot near its first corner.
    for (Polygon const& polygon : { road, meadow })
    {
        Point const sign = SignPosition(polygon);
        CHECK(Contains(polygon, sign));
        CHECK(std::hypot(sign.x - polygon[0].x, sign.y - polygon[0].y) < 10);
        CHECK(std::hypot(sign.x - polygon[0].x, sign.y - polygon[0].y) > 2);
    }

    // First corner is the reflex corner of the L.
    Polygon const ell = { { 50, 50 }, { 50, 100 }, { 0, 100 }, { 0, 0 }, { 100, 0 }, { 100, 50 } };
    CHECK(Contains(ell, SignPosition(ell)));

    CHECK(BeaconHeight(50.0f, -100000.0f) == 48.2f);
    CHECK(BeaconHeight(50.0f, 60.0f) == 58.2f);

    return Report("layout");
}
