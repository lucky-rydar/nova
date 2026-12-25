// Standalone test, no server needed: tests/run.sh
#include "LandPlotRules.h"
#include "check.h"

using namespace LandPlots;

int main()
{
    Polygon const good = { { 0, 0 }, { 100, 0 }, { 100, 100 }, { 0, 100 } };
    std::vector<NamedPolygon> const none;

    CHECK(ValidatePlot(good, none).empty());
    CHECK(!ValidatePlot({ { 0, 0 }, { 100, 0 } }, none).empty());
    CHECK(!ValidatePlot({ { 0, 0 }, { 100, 100 }, { 100, 0 }, { 0, 100 } }, none).empty());
    CHECK(!ValidatePlot({ { 0, 0 }, { 5, 0 }, { 5, 5 }, { 0, 5 } }, none).empty());              // too small
    CHECK(!ValidatePlot({ { 0, 0 }, { 550, 0 }, { 550, 550 }, { 0, 550 } }, none).empty());      // too large
    CHECK(!ValidatePlot({ { 0, 0 }, { 700, 0 }, { 700, 20 }, { 0, 20 } }, none).empty());        // too long
    CHECK(!ValidatePlot({ { 0, 0 }, { 1, 0 }, { 100, 100 }, { 0, 100 } }, none).empty());        // short edge

    Polygon many;
    for (int i = 0; i < 70; ++i)
        many.push_back({ double(i * 5), 0 });

    many.push_back({ 345, 100 });
    many.push_back({ 0, 100 });
    CHECK(!ValidatePlot(many, none).empty());        // more than 64 points
    many.erase(many.begin() + 1, many.begin() + 9);
    CHECK(ValidatePlot(many, none).empty());

    std::vector<NamedPolygon> const others = { { "Old Farm", { { 50, 50 }, { 150, 50 }, { 150, 150 }, { 50, 150 } } } };
    CHECK(ValidatePlot(good, others).find("Old Farm") != std::string::npos);

    CHECK(IsValidPlotName("Stormwind Road Plot"));
    CHECK(IsValidPlotName("O'Brien's Field"));
    CHECK(!IsValidPlotName(""));
    CHECK(!IsValidPlotName("   "));
    CHECK(!IsValidPlotName("a|cffff0000red"));
    CHECK(!IsValidPlotName("two\nlines"));
    CHECK(!IsValidPlotName(std::string(61, 'a')));

    std::string const text = FormatCorners({ { -9465, 165 }, { -9305, 175 }, { -9330, 320 } });
    CHECK(text == "-9465 165,-9305 175,-9330 320");
    Polygon const parsed = ParseCorners(text);
    CHECK(parsed.size() == 3 && parsed[0].x == -9465 && parsed[2].y == 320);
    CHECK(ParseCorners("").empty());
    CHECK(ParseCorners("1 2,nonsense").empty());
    CHECK(ParseCorners("1 2,3 4 5").empty());

    // Objects and a changed outline.
    Polygon const half = { { 0, 0 }, { 50, 0 }, { 50, 100 }, { 0, 100 } };
    CHECK(!FallsOutside(good, half, { 20, 20 }, 5));
    CHECK(FallsOutside(good, half, { 80, 20 }, 1));      // center outside
    CHECK(FallsOutside(good, half, { 48, 20 }, 5));      // footprint would cross the new edge
    CHECK(!FallsOutside(good, half, { 2, 20 }, 5));      // crossed the edge before, no worse for the rule

    // Factions of the mobs shown to game masters.
    CHECK(!IsFriendOfPlayers(0) && !IsFriendOfPlayers(8));
    CHECK(IsFriendOfPlayers(1) && IsFriendOfPlayers(2) && IsFriendOfPlayers(4));

    return Report("rules");
}
