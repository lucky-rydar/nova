#ifndef MOD_LAND_PLOTS_MGR_H
#define MOD_LAND_PLOTS_MGR_H

#include "Define.h"
#include "LandPlotSpawns.h"
#include "LandPolygon.h"
#include "ObjectGuid.h"
#include <map>
#include <string>
#include <unordered_map>

class Player;

namespace LandPlots
{
    struct Plot
    {
        uint32 id = 0;
        std::string name;
        uint32 mapId = 0;
        uint32 zoneId = 0;
        uint32 questId = 0;   // preview quest that draws this plot
        uint32 price = 0;     // copper
        Polygon corners;      // whole yards, so the client draws exactly what the server checks
        Point sign{};
    };

    // Plots live in the characters database (mod_land_plot). Everything else, the
    // quest POI and the world markers, is derived from them here.
    // Changed only from the world thread (startup and chat commands), never while maps update.
    class PlotMgr
    {
    public:
        static PlotMgr* instance();

        void LoadConfig();
        void LoadPlots();

        [[nodiscard]] bool IsEnabled() const { return _enabled; }
        [[nodiscard]] bool IsAnnounceEnabled() const { return _announce; }
        [[nodiscard]] uint32 GetBeamSpell() const { return _enabled ? _beamSpell : 0; }
        // Spawn id of the beacon a boundary beacon points its beam at, or 0.
        [[nodiscard]] uint32 GetNextBeacon(uint32 spawnId) const;
        [[nodiscard]] std::map<uint32, Plot> const& GetPlots() const { return _plots; }
        [[nodiscard]] Plot const* GetPlot(uint32 id) const;
        [[nodiscard]] Plot const* GetPlotBySign(uint32 spawnId) const;
        [[nodiscard]] Plot const* GetPlotByQuest(uint32 questId) const;
        [[nodiscard]] Plot const* FindPlotAt(uint32 mapId, float x, float y) const;

        // Editor. All results are messages for the GM.
        std::string CreateDraft(Player* player, std::string const& name);
        std::string AddDraftPoint(Player* player);
        std::string UndoDraftPoint(Player* player);
        std::string CancelDraft(ObjectGuid guid);
        std::string SaveDraft(Player* player);
        // An owned or built-on plot is deleted only with force.
        std::string DeletePlot(uint32 id, bool force);

    private:
        struct Draft
        {
            std::string name;
            uint32 mapId = 0;
            uint32 zoneId = 0;
            Polygon corners;
            Markers markers;
        };

        void SpawnPlot(Plot const& plot);
        void ShowDraft(Draft& draft);
        void SyncQuestPoi() const;
        [[nodiscard]] std::string CheckPolygon(uint32 mapId, Polygon const& polygon) const;
        [[nodiscard]] uint32 FindFreeQuest() const;

        bool _enabled = true;
        bool _announce = true;
        uint32 _beamSpell = 0;
        std::map<uint32, Plot> _plots;
        std::map<uint32, Markers> _markers;                // by plot id
        std::unordered_map<uint32, uint32> _beaconLinks;
        std::unordered_map<ObjectGuid, Draft> _drafts;     // by GM
    };

    // True for the quest ids of land maps.
    bool IsLandQuest(uint32 questId);
    // Puts a plot's preview quest into the quest log. Returns false with a reason in chat.
    bool ShowQuest(Player* player, Plot const& plot);
    // Removes every quest of this module's range from the quest log.
    uint32 HideQuests(Player* player);
    // Removes land maps whose plot no longer exists.
    void RemoveStaleQuests(Player* player);
}

#define sLandPlotMgr LandPlots::PlotMgr::instance()

#endif
