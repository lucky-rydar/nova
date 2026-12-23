#ifndef MOD_LAND_PLOTS_MGR_H
#define MOD_LAND_PLOTS_MGR_H

#include "Define.h"
#include "LandPolygon.h"
#include <map>
#include <string>

class Player;

namespace LandPlots
{
    struct Plot
    {
        uint32 id = 0;
        std::string name;
        uint32 mapId = 0;
        uint32 questId = 0;   // preview quest that draws this plot
        uint32 poiId = 0;     // quest_poi.id inside that quest
        uint32 price = 0;     // copper
    };

    class PlotMgr
    {
    public:
        static PlotMgr* instance();

        void LoadConfig();
        void LoadPlots();

        [[nodiscard]] bool IsEnabled() const { return _enabled; }
        [[nodiscard]] std::map<uint32, Plot> const& GetPlots() const { return _plots; }
        [[nodiscard]] Plot const* GetPlot(uint32 id) const;
        [[nodiscard]] Plot const* FindPlotAt(uint32 mapId, float x, float y) const;

        // Polygon points come from quest_poi_points, the same rows the client
        // draws, so the map and the server check cannot drift apart.
        [[nodiscard]] Polygon GetPolygon(Plot const& plot) const;

    private:
        bool _enabled = true;
        std::map<uint32, Plot> _plots;
    };

    // Puts a preview quest into the quest log. Returns false with a reason in chat.
    bool ShowQuest(Player* player, uint32 questId);
    // Removes every quest of this module's range from the quest log.
    uint32 HideQuests(Player* player);
}

#define sLandPlotMgr LandPlots::PlotMgr::instance()

#endif
