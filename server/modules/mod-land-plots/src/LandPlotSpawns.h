#ifndef MOD_LAND_PLOTS_SPAWNS_H
#define MOD_LAND_PLOTS_SPAWNS_H

#include "Define.h"
#include "LandPlotLayout.h"
#include <unordered_map>
#include <vector>

namespace LandPlots
{
    // World objects of one plot or draft. They exist only as in-memory spawn data
    // registered in the map grids, so they return with their grid and are never
    // written to the creature and gameobject tables.
    struct Markers
    {
        uint32 mapId = 0;
        std::vector<uint32> beacons;    // creature spawn ids
        uint32 sign = 0;                // gameobject spawn id, 0 for none
    };

    // links receives the spawn id each beacon points its beam at.
    Markers SpawnMarkers(uint32 mapId, std::vector<Beacon> const& beacons, Point const* sign,
        std::unordered_map<uint32, uint32>& links);
    void DespawnMarkers(Markers& markers, std::unordered_map<uint32, uint32>& links);
}

#endif
