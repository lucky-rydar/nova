/*
 * What a new plot must satisfy and how its corners are stored. Free of any
 * AzerothCore dependency, see tests/test_rules.cxx.
 */
#ifndef MOD_LAND_PLOTS_RULES_H
#define MOD_LAND_PLOTS_RULES_H

#include "LandPolygon.h"
#include "PlaceableGeometry.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

namespace LandPlots
{
    constexpr std::size_t MIN_CORNERS = 3;
    constexpr std::size_t MAX_CORNERS = 64;
    constexpr double MIN_EDGE = 3;             // yards
    constexpr double MIN_AREA = 100;           // square yards
    constexpr double MAX_AREA = 250000;
    constexpr double MAX_SIDE = 600;           // of the bounding box
    constexpr double MAX_PERIMETER = 2400;     // bounds the number of boundary beacons
    constexpr std::size_t MAX_NAME_LENGTH = 60;

    struct NamedPolygon
    {
        std::string name;
        Polygon polygon;
    };

    // The reason the plot cannot be saved, or an empty string.
    inline std::string ValidatePlot(Polygon const& polygon, std::vector<NamedPolygon> const& others)
    {
        if (polygon.size() < MIN_CORNERS)
            return "A plot needs at least 3 points.";

        if (polygon.size() > MAX_CORNERS)
            return "A plot can have at most 64 points.";

        double minX = polygon[0].x, maxX = polygon[0].x, minY = polygon[0].y, maxY = polygon[0].y;
        for (std::size_t i = 0; i < polygon.size(); ++i)
        {
            Point const& a = polygon[i];
            Point const& b = polygon[(i + 1) % polygon.size()];
            if (std::hypot(b.x - a.x, b.y - a.y) < MIN_EDGE)
                return "Two neighbouring points are closer than 3 yards.";

            minX = std::min(minX, a.x);
            maxX = std::max(maxX, a.x);
            minY = std::min(minY, a.y);
            maxY = std::max(maxY, a.y);
        }

        if (!IsSimple(polygon))
            return "The boundary crosses or touches itself.";

        if (Area(polygon) < MIN_AREA)
            return "The plot is too small (at least 100 square yards).";

        if (Area(polygon) > MAX_AREA || maxX - minX > MAX_SIDE || maxY - minY > MAX_SIDE
            || Perimeter(polygon) > MAX_PERIMETER)
            return "The plot is too large (at most 600 yards across, 250000 square yards, 2400 yards around).";

        for (NamedPolygon const& other : others)
            if (Overlaps(polygon, other.polygon))
                return "The plot overlaps or touches \"" + other.name + "\".";

        return "";
    }

    // True if changing the outline would leave a placed object behind: its center is not in the new
    // outline, or its footprint fitted before and does not anymore.
    inline bool FallsOutside(Polygon const& before, Polygon const& after, Point const& center, double radius)
    {
        return !Contains(after, center)
            || (ContainsCircle(before, center, radius) && !ContainsCircle(after, center, radius));
    }

    // Names end up in chat, where '|' starts a formatting code.
    inline bool IsValidPlotName(std::string const& name)
    {
        if (name.size() > MAX_NAME_LENGTH || name.find_first_not_of(' ') == std::string::npos)
            return false;

        return std::none_of(name.begin(), name.end(),
            [](char c) { return c == '|' || static_cast<unsigned char>(c) < 32; });
    }

    // Stored form of the corners, in whole yards: "x y,x y,x y".
    inline std::string FormatCorners(Polygon const& polygon)
    {
        std::ostringstream out;
        for (std::size_t i = 0; i < polygon.size(); ++i)
            out << (i ? "," : "") << std::lround(polygon[i].x) << ' ' << std::lround(polygon[i].y);

        return out.str();
    }

    // Empty if the text is not in the stored form.
    inline Polygon ParseCorners(std::string const& text)
    {
        Polygon polygon;
        std::istringstream in(text);
        std::string pair;
        while (std::getline(in, pair, ','))
        {
            std::istringstream values(pair);
            Point point{};
            std::string rest;
            if (!(values >> point.x >> point.y) || (values >> rest))
                return {};

            polygon.push_back(point);
        }

        return polygon;
    }
    // friendGroup of a faction template: 1 all players, 2 Alliance, 4 Horde.
    inline bool IsFriendOfPlayers(std::uint32_t friendGroup)
    {
        return (friendGroup & 7) != 0;
    }
}

#endif
