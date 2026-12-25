#ifndef MOD_LAND_PLOTS_MGR_H
#define MOD_LAND_PLOTS_MGR_H

#include "Define.h"
#include "LandPlotSpawns.h"
#include "LandPolygon.h"
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace LandPlots
{
    struct Plot
    {
        uint32 id = 0;
        std::string name;
        uint32 mapId = 0;
        uint32 zoneId = 0;
        uint32 slot = 0;      // selects the deed item
        uint32 price = 0;     // copper
        Polygon corners;      // whole yards, so the client draws exactly what the server checks
        Point sign{};
    };

    // A placed object that would be left outside a changed outline.
    struct OutsideObject
    {
        uint32 id;
        std::string name;
        float x;
        float y;
    };

    struct PlotCheck
    {
        std::string error;                    // empty if the plot can be saved
        std::vector<OutsideObject> outside;
        Polygon corners;                      // as they would be stored, whole yards
        uint32 zoneId = 0;
    };

    struct PlotSave
    {
        PlotCheck check;       // check.error is set if nothing was saved
        uint32 plotId = 0;
        std::string message;
    };

    struct PlotDelete
    {
        bool ok = false;
        bool needForce = false;
        std::string message;
    };

    // Plots live in the characters database (mod_land_plot), the world markers are derived from them here.
    // Changed only from the world thread (startup, commands, addon requests), never while maps update.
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
        [[nodiscard]] Plot const* GetPlotBySlot(uint32 slot) const;
        [[nodiscard]] Plot const* FindPlotAt(uint32 mapId, float x, float y) const;

        // Editor. plotId 0 stands for a new plot.
        [[nodiscard]] PlotCheck CheckPlot(uint32 plotId, uint32 mapId, Polygon const& corners) const;
        PlotSave SavePlot(uint32 plotId, std::string const& name, uint32 mapId, Polygon const& corners);
        // An owned or built-on plot is deleted only with force.
        PlotDelete DeletePlot(uint32 id, bool force);

    private:
        void SpawnPlot(Plot const& plot);
        [[nodiscard]] uint32 FindFreeSlot() const;    // DEED_SLOTS if all are taken

        bool _enabled = true;
        bool _announce = true;
        uint32 _beamSpell = 0;
        std::map<uint32, Plot> _plots;
        std::map<uint32, Markers> _markers;                // by plot id
        std::unordered_map<uint32, uint32> _beaconLinks;
    };
}

#define sLandPlotMgr LandPlots::PlotMgr::instance()

#endif
