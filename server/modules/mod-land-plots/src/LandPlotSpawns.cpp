#include "LandPlotSpawns.h"
#include "Creature.h"
#include "GameObject.h"
#include "GridTerrainData.h"
#include "Log.h"
#include "Map.h"
#include "MapMgr.h"
#include "Object.h"
#include "ObjectDefines.h"
#include "ObjectMgr.h"

namespace LandPlots
{
    namespace
    {
        constexpr uint32 NPC_BEACON = 900002;
        constexpr uint32 GO_PLOT_SIGN = 900100;

        float GroundHeight(Map* map, Point const& pos)
        {
            return map->GetHeight(float(pos.x), float(pos.y), MAX_HEIGHT, false);
        }

        float MarkerHeight(Map* map, Point const& pos)
        {
            float const ground = GroundHeight(map, pos);
            LiquidData const liquid = map->GetLiquidData(PHASEMASK_NORMAL, float(pos.x), float(pos.y), ground,
                DEFAULT_COLLISION_HEIGHT, {});
            return BeaconHeight(ground, liquid.Status == LIQUID_MAP_NO_WATER ? INVALID_HEIGHT : liquid.Level);
        }
    }

    Markers SpawnMarkers(uint32 mapId, std::vector<Beacon> const& beacons, Point const* sign,
        std::unordered_map<uint32, uint32>& links)
    {
        Markers markers;
        markers.mapId = mapId;
        Map* map = sMapMgr->CreateBaseMap(mapId);
        if (!map)
            return markers;

        for (Beacon const& beacon : beacons)
        {
            uint32 const spawnId = sObjectMgr->AddCreData(NPC_BEACON, mapId, float(beacon.pos.x),
                float(beacon.pos.y), MarkerHeight(map, beacon.pos), 0.0f);
            // Keeps indices in step with Beacon::target even when a spawn fails.
            markers.beacons.push_back(spawnId);
        }

        for (std::size_t i = 0; i < beacons.size(); ++i)
            if (beacons[i].target >= 0 && markers.beacons[i])
                links[markers.beacons[i]] = markers.beacons[beacons[i].target];

        if (sign)
            markers.sign = sObjectMgr->AddGOData(GO_PLOT_SIGN, mapId, float(sign->x), float(sign->y),
                GroundHeight(map, *sign), 0.0f, 0, 0.0f, 0.0f, 0.0f, 1.0f);

        if ((sign && !markers.sign) || (!markers.beacons.empty() && !markers.beacons.front()))
            LOG_ERROR("module", "mod-land-plots: could not spawn plot markers. Is the module's world SQL applied?");

        return markers;
    }

    void DespawnMarkers(Markers& markers, std::unordered_map<uint32, uint32>& links)
    {
        Map* map = sMapMgr->CreateBaseMap(markers.mapId);

        // Removing from the world is immediate, deletion follows at the next map update.
        for (uint32 const spawnId : markers.beacons)
        {
            links.erase(spawnId);
            if (!spawnId)
                continue;

            std::vector<Creature*> loaded;
            if (map)
            {
                auto const bounds = map->GetCreatureBySpawnIdStore().equal_range(spawnId);
                for (auto itr = bounds.first; itr != bounds.second; ++itr)
                    loaded.push_back(itr->second);
            }

            for (Creature* creature : loaded)
                creature->AddObjectToRemoveList();

            sObjectMgr->DeleteCreatureData(spawnId);
        }

        if (markers.sign)
        {
            std::vector<GameObject*> loaded;
            if (map)
            {
                auto const bounds = map->GetGameObjectBySpawnIdStore().equal_range(markers.sign);
                for (auto itr = bounds.first; itr != bounds.second; ++itr)
                    loaded.push_back(itr->second);
            }

            for (GameObject* go : loaded)
                go->AddObjectToRemoveList();

            sObjectMgr->DeleteGOData(markers.sign);
        }

        markers.beacons.clear();
        markers.sign = 0;
    }
}
