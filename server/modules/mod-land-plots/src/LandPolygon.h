/*
 * Pure polygon geometry, deliberately free of any AzerothCore dependency so
 * it can be unit tested without building the server.
 */
#ifndef MOD_LAND_PLOTS_POLYGON_H
#define MOD_LAND_PLOTS_POLYGON_H

#include <cmath>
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

    // Which side of the line a-b the point is on: 1, -1, or 0 when on the line.
    inline int Side(Point const& a, Point const& b, Point const& p)
    {
        double const cross = (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
        return cross > 1e-6 ? 1 : (cross < -1e-6 ? -1 : 0);
    }

    // True if the segments a-b and c-d cross or touch.
    inline bool SegmentsIntersect(Point const& a, Point const& b, Point const& c, Point const& d)
    {
        if (IsOnSegment(c, a, b) || IsOnSegment(d, a, b) || IsOnSegment(a, c, d) || IsOnSegment(b, c, d))
            return true;

        return Side(a, b, c) * Side(a, b, d) < 0 && Side(c, d, a) * Side(c, d, b) < 0;
    }

    inline double Area(Polygon const& polygon)
    {
        double twice = 0;
        for (std::size_t i = 0; i < polygon.size(); ++i)
        {
            Point const& a = polygon[i];
            Point const& b = polygon[(i + 1) % polygon.size()];
            twice += a.x * b.y - b.x * a.y;
        }

        return std::fabs(twice) / 2;
    }

    inline double Perimeter(Polygon const& polygon)
    {
        double length = 0;
        for (std::size_t i = 0; i < polygon.size(); ++i)
        {
            Point const& a = polygon[i];
            Point const& b = polygon[(i + 1) % polygon.size()];
            length += std::hypot(b.x - a.x, b.y - a.y);
        }

        return length;
    }

    // True if no two edges cross or touch, apart from neighbours meeting in their shared corner.
    inline bool IsSimple(Polygon const& polygon)
    {
        std::size_t const n = polygon.size();
        if (n < 3)
            return false;

        for (std::size_t i = 0; i < n; ++i)
        {
            Point const& a = polygon[i];
            Point const& b = polygon[(i + 1) % n];
            Point const& next = polygon[(i + 2) % n];

            // Neighbour edges must not fold back onto each other (also catches repeated points).
            if (IsOnSegment(next, a, b) || IsOnSegment(a, b, next))
                return false;

            for (std::size_t j = i + 2; j < n; ++j)
                if ((j + 1) % n != i && SegmentsIntersect(a, b, polygon[j], polygon[(j + 1) % n]))
                    return false;
        }

        return true;
    }

    // True if the polygons share any point, including a touching edge or corner.
    inline bool Overlaps(Polygon const& first, Polygon const& second)
    {
        if (first.size() < 3 || second.size() < 3)
            return false;

        for (std::size_t i = 0; i < first.size(); ++i)
            for (std::size_t j = 0; j < second.size(); ++j)
                if (SegmentsIntersect(first[i], first[(i + 1) % first.size()],
                    second[j], second[(j + 1) % second.size()]))
                    return true;

        return Contains(first, second[0]) || Contains(second, first[0]);
    }
}

#endif
