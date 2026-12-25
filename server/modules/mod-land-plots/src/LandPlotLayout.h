/*
 * Where the world markers of a plot go. Free of any AzerothCore dependency,
 * see tests/test_layout.cxx.
 */
#ifndef MOD_LAND_PLOTS_LAYOUT_H
#define MOD_LAND_PLOTS_LAYOUT_H

#include "LandPolygon.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace LandPlots
{
    constexpr double BEACON_SPACING = 8;       // yards; beams are straight, so keep short
    constexpr float BEACON_Z_OFFSET = -1.8f;   // relative to the ground or water surface
    constexpr std::size_t TICK_EVERY = 2;      // every Nth boundary beacon gets a tick
    constexpr double TICK_LENGTH = 4;          // yards

    struct Beacon
    {
        Point pos;
        int target;    // index of the beacon its beam points at, -1 for none
    };

    inline float BeaconHeight(float ground, float water)
    {
        return std::max(ground, water) + BEACON_Z_OFFSET;
    }

    inline double RoundToTenth(double value)
    {
        return std::nearbyint(value * 10) / 10;
    }

    // Contains() without the edges: a tick running along the boundary would not show the inner side.
    inline bool IsStrictlyInside(Polygon const& polygon, Point const& p)
    {
        for (std::size_t i = 0; i < polygon.size(); ++i)
            if (IsOnSegment(p, polygon[i], polygon[(i + 1) % polygon.size()]))
                return false;

        return Contains(polygon, p);
    }

    // A chain of beacons along the boundary. A closed one also gets ticks: short lines
    // from the boundary into the plot. A beacon draws one beam only, so each tick is
    // one more beacon aiming at a boundary beacon.
    inline std::vector<Beacon> BoundaryBeacons(Polygon const& corners, bool closed)
    {
        std::vector<Beacon> beacons;
        if (corners.empty())
            return beacons;

        std::size_t const edges = closed ? corners.size() : corners.size() - 1;
        for (std::size_t i = 0; i < edges; ++i)
        {
            Point const& a = corners[i];
            Point const& b = corners[(i + 1) % corners.size()];
            int const steps = std::max(1, int(std::nearbyint(std::hypot(b.x - a.x, b.y - a.y) / BEACON_SPACING)));
            for (int step = 0; step < steps; ++step)
                beacons.push_back({ { RoundToTenth(a.x + (b.x - a.x) * step / steps),
                    RoundToTenth(a.y + (b.y - a.y) * step / steps) }, int(beacons.size()) + 1 });
        }

        if (!closed)
        {
            beacons.push_back({ corners.back(), -1 });
            return beacons;
        }

        std::size_t const ring = beacons.size();
        beacons.back().target = 0;
        for (std::size_t n = 0; n < ring; n += TICK_EVERY)
        {
            Point const pos = beacons[n].pos;
            Point const next = beacons[(n + 1) % ring].pos;
            double const length = std::hypot(next.x - pos.x, next.y - pos.y);
            if (length <= 0)
                continue;

            double const normalX = -(next.y - pos.y) / length;
            double const normalY = (next.x - pos.x) / length;
            for (int side : { 1, -1 })
            {
                Point const inner{ RoundToTenth(pos.x + side * normalX * TICK_LENGTH),
                    RoundToTenth(pos.y + side * normalY * TICK_LENGTH) };
                if (IsStrictlyInside(corners, inner))
                {
                    beacons.push_back({ inner, int(n) });
                    break;
                }
            }
        }

        return beacons;
    }

    // A spot inside the plot, a few yards from its first corner along the corner's bisector.
    inline Point SignPosition(Polygon const& corners)
    {
        if (corners.size() < 3)
            return corners.empty() ? Point{ 0, 0 } : corners[0];

        Point const corner = corners[0];
        Point const previous = corners.back();
        Point const next = corners[1];
        double const toPrevious = std::hypot(previous.x - corner.x, previous.y - corner.y);
        double const toNext = std::hypot(next.x - corner.x, next.y - corner.y);
        double x = (previous.x - corner.x) / toPrevious + (next.x - corner.x) / toNext;
        double y = (previous.y - corner.y) / toPrevious + (next.y - corner.y) / toNext;
        double length = std::hypot(x, y);
        if (length < 1e-3)    // the corner is in the middle of a straight line
        {
            x = -(next.y - corner.y);
            y = next.x - corner.x;
            length = toNext;
        }

        for (double distance : { 8.0, 5.0, 3.0, 1.0 })
            for (int side : { 1, -1 })
            {
                Point const spot{ corner.x + side * x / length * distance, corner.y + side * y / length * distance };
                if (Contains(corners, spot))
                    return spot;
            }

        return corner;
    }
}

#endif
