/*
 * Geometry of placed objects, free of any AzerothCore dependency, see
 * tests/test_placeable.cxx.
 */
#ifndef MOD_LAND_PLOTS_PLACEABLE_GEOMETRY_H
#define MOD_LAND_PLOTS_PLACEABLE_GEOMETRY_H

#include "LandPolygon.h"
#include <cmath>
#include <cstddef>

namespace LandPlots
{
    inline double DistanceToSegment(Point const& p, Point const& a, Point const& b)
    {
        double const dx = b.x - a.x;
        double const dy = b.y - a.y;
        double const lengthSquared = dx * dx + dy * dy;
        double t = lengthSquared > 0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / lengthSquared : 0;
        t = t < 0 ? 0 : (t > 1 ? 1 : t);
        return std::hypot(p.x - a.x - t * dx, p.y - a.y - t * dy);
    }

    // True if the whole circle lies inside the polygon. Touching the boundary is allowed.
    inline bool ContainsCircle(Polygon const& polygon, Point const& center, double radius)
    {
        if (!Contains(polygon, center))
            return false;

        for (std::size_t i = 0; i < polygon.size(); ++i)
            if (DistanceToSegment(center, polygon[i], polygon[(i + 1) % polygon.size()]) < radius)
                return false;

        return true;
    }

    // The point the given yards ahead and to the left of someone at `from` looking along `facing`
    // (radians, counterclockwise from the x axis).
    inline Point Offset(Point const& from, double facing, double ahead, double left)
    {
        double const c = std::cos(facing);
        double const s = std::sin(facing);
        return { from.x + ahead * c - left * s, from.y + ahead * s + left * c };
    }

    // The angle in [0, 2 pi).
    inline float WrapAngle(float angle)
    {
        constexpr float TWO_PI = 6.2831853f;
        angle = std::fmod(angle, TWO_PI);
        if (angle < 0)
            angle += TWO_PI;

        return angle < TWO_PI ? angle : 0.0f;
    }
}

#endif
