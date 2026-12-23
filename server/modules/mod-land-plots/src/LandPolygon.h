/*
 * Pure polygon geometry, deliberately free of any AzerothCore dependency so
 * it can be unit tested without building the server.
 */
#ifndef MOD_LAND_PLOTS_POLYGON_H
#define MOD_LAND_PLOTS_POLYGON_H

#include <cstddef>
#include <vector>

namespace LandPlots
{
    struct Point
    {
        double x;
        double y;
    };

    using Polygon = std::vector<Point>;

    // True if (p) lies on the segment a-b.
    inline bool IsOnSegment(Point const& p, Point const& a, Point const& b)
    {
        double const cross = (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
        if (cross > 1e-6 || cross < -1e-6)
            return false;

        return p.x >= (a.x < b.x ? a.x : b.x) && p.x <= (a.x < b.x ? b.x : a.x)
            && p.y >= (a.y < b.y ? a.y : b.y) && p.y <= (a.y < b.y ? b.y : a.y);
    }

    // Even-odd ray casting. Points on an edge or a vertex count as inside.
    inline bool Contains(Polygon const& polygon, Point const& p)
    {
        if (polygon.size() < 3)
            return false;

        bool inside = false;
        for (std::size_t i = 0, j = polygon.size() - 1; i < polygon.size(); j = i++)
        {
            Point const& a = polygon[i];
            Point const& b = polygon[j];

            if (IsOnSegment(p, a, b))
                return true;

            if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x)
                inside = !inside;
        }

        return inside;
    }
}

#endif
