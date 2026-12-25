#include "LandPlotMgr.h"
#include "Config.h"
#include "CreatureData.h"
#include "DBCStores.h"
#include "DatabaseEnv.h"
#include "Field.h"
#include "GridDefines.h"
#include "LandBuild.h"
#include "LandDeed.h"
#include "LandDeedRules.h"
#include "LandPlotApi.h"
#include "LandPlotLayout.h"
#include "LandPlotRules.h"
#include "Log.h"
#include "Map.h"
#include "MapMgr.h"
#include "ObjectMgr.h"
#include "PlaceableObjects.h"
#include "QueryResult.h"
#include "StringFormat.h"
#include <cmath>

namespace LandPlots
{
    namespace
    {
        // The client has a world map for the zone.
        bool HasWorldMap(uint32 zoneId)
        {
            // Map2ZoneCoordinates leaves the values alone for a zone that WorldMapArea.dbc does not list.
            float x = 1.0e9f;
            float y = 2.0e9f;
            Map2ZoneCoordinates(x, y, zoneId);
            return x != 1.0e9f || y != 2.0e9f;
        }

        // Spawned quest givers and vendors, which players may be unable to reach on a private plot.
        std::string DescribeServiceNpcs(uint32 mapId, Polygon const& polygon)
        {
            uint32 count = 0;
            std::string names;
            for (auto const& [spawnId, data] : sObjectMgr->GetAllCreatureData())
            {
                if (data.mapid != mapId || !Contains(polygon, { data.posX, data.posY }))
                    continue;

                CreatureTemplate const* creature = sObjectMgr->GetCreatureTemplate(data.id);
                if (!creature)
                    continue;

                uint32 const flags = data.npcflag ? data.npcflag : creature->npcflag;
                if (!(flags & (UNIT_NPC_FLAG_QUESTGIVER | UNIT_NPC_FLAG_VENDOR_MASK)))
                    continue;

                if (++count <= 5)
                    names += (names.empty() ? "" : ", ") + creature->Name;
            }

            if (!count)
                return "";

            return Acore::StringFormat(" Warning: {} quest giver(s) or vendor(s) stand inside: {}{}.", count, names,
                count > 5 ? ", ..." : "");
        }
    }

    PlotMgr* PlotMgr::instance()
    {
        static PlotMgr instance;
        return &instance;
    }

    void PlotMgr::LoadConfig()
    {
        _enabled = sConfigMgr->GetOption<bool>("LandPlots.Enable", true);
        _announce = sConfigMgr->GetOption<bool>("LandPlots.Announce", true);
        _beamSpell = sConfigMgr->GetOption<uint32>("LandPlots.Boundary.BeamSpell", 40227);

        uint32 const defaultPrice = sConfigMgr->GetOption<uint32>("LandPlots.Price.Default", 1000000);
        for (auto& [id, plot] : _plots)
        {
            std::string const key = Acore::StringFormat("LandPlots.Price.{}", id);
            plot.price = sConfigMgr->GetOption<uint32>(key, defaultPrice, false);
        }
    }

    // Once, at startup.
    void PlotMgr::LoadPlots()
    {
        if (QueryResult result = CharacterDatabase.Query(
            "SELECT id, name, map, zone, quest_id, corners, sign_x, sign_y FROM mod_land_plot ORDER BY id"))
        {
            do
            {
                Field* fields = result->Fetch();
                Plot plot;
                plot.id = fields[0].Get<uint32>();
                plot.name = fields[1].Get<std::string>();
                plot.mapId = fields[2].Get<uint16>();
                plot.zoneId = fields[3].Get<uint32>();
                plot.slot = fields[4].Get<uint32>() - SLOT_COLUMN_BASE;    // wraps to a bad slot below the base
                plot.corners = ParseCorners(fields[5].Get<std::string>());
                plot.sign = { fields[6].Get<float>(), fields[7].Get<float>() };

                if (plot.corners.size() < MIN_CORNERS || plot.slot >= DEED_SLOTS)
                {
                    LOG_ERROR("module", "mod-land-plots: plot {} has bad corners or slot, skipped.", plot.id);
                    continue;
                }

                _plots[plot.id] = plot;
            } while (result->NextRow());
        }

        LoadConfig();
        for (auto const& [id, plot] : _plots)
            SpawnPlot(plot);

        LoadDeeds();

        LOG_INFO("server.loading", ">> mod-land-plots: loaded {} plots", _plots.size());
    }

    void PlotMgr::SpawnPlot(Plot const& plot)
    {
        _markers[plot.id] = SpawnMarkers(plot.mapId, BoundaryBeacons(plot.corners), &plot.sign, _beaconLinks);
    }

    Plot const* PlotMgr::GetPlot(uint32 id) const
    {
        auto const itr = _plots.find(id);
        return itr != _plots.end() ? &itr->second : nullptr;
    }

    Plot const* PlotMgr::GetPlotBySign(uint32 spawnId) const
    {
        for (auto const& [id, markers] : _markers)
            if (markers.sign == spawnId)
                return GetPlot(id);

        return nullptr;
    }

    Plot const* PlotMgr::GetPlotBySlot(uint32 slot) const
    {
        for (auto const& [id, plot] : _plots)
            if (plot.slot == slot)
                return &plot;

        return nullptr;
    }

    uint32 PlotMgr::GetNextBeacon(uint32 spawnId) const
    {
        auto const itr = _beaconLinks.find(spawnId);
        return itr != _beaconLinks.end() ? itr->second : 0;
    }

    Plot const* PlotMgr::FindPlotAt(uint32 mapId, float x, float y) const
    {
        for (auto const& [id, plot] : _plots)
            if (plot.mapId == mapId && Contains(plot.corners, { x, y }))
                return &plot;

        return nullptr;
    }

    uint32 PlotMgr::FindFreeSlot() const
    {
        uint32 slot = 0;
        while (slot < DEED_SLOTS && GetPlotBySlot(slot))
            ++slot;

        return slot;
    }

    PlotCheck PlotMgr::CheckPlot(uint32 plotId, uint32 mapId, Polygon const& corners) const
    {
        PlotCheck check;
        Plot const* old = GetPlot(plotId);
        if (plotId && !old)
        {
            check.error = "No such plot.";
            return check;
        }

        if (old && old->mapId != mapId)
        {
            check.error = "A plot cannot be moved to another map.";
            return check;
        }

        // CreateBaseMap asserts on an unknown id.
        MapEntry const* mapEntry = sMapStore.LookupEntry(mapId);
        if (!mapEntry || mapEntry->Instanceable())
        {
            check.error = "Plots cannot be created on this map.";
            return check;
        }

        if (corners.size() > MAX_CORNERS)
        {
            check.error = Acore::StringFormat("A plot can have at most {} points.", MAX_CORNERS);
            return check;
        }

        for (Point const& corner : corners)
        {
            Point const whole{ std::round(corner.x), std::round(corner.y) };
            if (!Acore::IsValidMapCoord(float(whole.x), float(whole.y)))
            {
                check.error = "A point is outside the map.";
                return check;
            }

            check.corners.push_back(whole);
        }

        std::vector<NamedPolygon> others;
        for (auto const& [id, plot] : _plots)
            if (plot.mapId == mapId && id != plotId)
                others.push_back({ plot.name, plot.corners });

        check.error = ValidatePlot(check.corners, others);
        if (!check.error.empty())
            return check;

        // Nobody has to stand there, so the zone is read where the sign will be.
        Point const sign = SignPosition(check.corners);
        Map* map = sMapMgr->CreateBaseMap(mapId);
        float const ground = map ? map->GetHeight(float(sign.x), float(sign.y), MAX_HEIGHT, false) : INVALID_HEIGHT;
        if (ground > INVALID_HEIGHT)
            check.zoneId = map->GetZoneId(PHASEMASK_NORMAL, float(sign.x), float(sign.y), ground);

        if (!check.zoneId || !HasWorldMap(check.zoneId))
        {
            check.error = "This zone has no world map, plots cannot be created here.";
            return check;
        }

        if (!old)
        {
            if (FindFreeSlot() >= DEED_SLOTS)
                check.error = "All 100 plot slots are in use.";

            return check;
        }

        for (PlacedObject const* object : GetPlotObjects(plotId))
        {
            Point const center{ object->pos.GetPositionX(), object->pos.GetPositionY() };
            if (object->mapId == mapId
                && FallsOutside(old->corners, check.corners, center, object->placeable->radius))
                check.outside.push_back({ object->id, object->placeable->name, object->pos.GetPositionX(),
                    object->pos.GetPositionY() });
        }

        if (!check.outside.empty())
            check.error = Acore::StringFormat("{} placed object(s) would be outside the new boundary.",
                check.outside.size());

        return check;
    }

    PlotSave PlotMgr::SavePlot(uint32 plotId, std::string const& name, uint32 mapId, Polygon const& corners)
    {
        PlotSave result;
        if (!IsValidPlotName(name))
        {
            result.check.error = "The name must have 1 to 60 characters and no '|'.";
            return result;
        }

        result.check = CheckPlot(plotId, mapId, corners);
        if (!result.check.error.empty())
            return result;

        Plot plot = plotId ? _plots[plotId] : Plot();
        plot.name = name;
        plot.mapId = mapId;
        plot.zoneId = result.check.zoneId;
        plot.corners = result.check.corners;
        plot.sign = SignPosition(plot.corners);

        std::string escaped = plot.name;
        CharacterDatabase.EscapeString(escaped);
        if (plotId)
            CharacterDatabase.DirectExecute("UPDATE mod_land_plot SET name = '{}', zone = {}, corners = '{}', "
                "sign_x = {}, sign_y = {} WHERE id = {}", escaped, plot.zoneId, FormatCorners(plot.corners),
                plot.sign.x, plot.sign.y, plotId);
        else
        {
            plot.slot = FindFreeSlot();
            uint32 const column = SLOT_COLUMN_BASE + plot.slot;
            CharacterDatabase.DirectExecute("INSERT INTO mod_land_plot (name, map, zone, quest_id, corners, "
                "sign_x, sign_y) VALUES ('{}', {}, {}, {}, '{}', {}, {})", escaped, plot.mapId, plot.zoneId,
                column, FormatCorners(plot.corners), plot.sign.x, plot.sign.y);

            QueryResult row = CharacterDatabase.Query("SELECT id FROM mod_land_plot WHERE quest_id = {}", column);
            if (!row)
            {
                result.check.error = "Not saved, database error. See the server log.";
                return result;
            }

            plot.id = row->Fetch()[0].Get<uint32>();
        }

        uint32 const id = plot.id;
        if (auto const itr = _markers.find(id); itr != _markers.end())
            DespawnMarkers(itr->second, _beaconLinks);

        _plots[id] = plot;
        LoadConfig();    // sets the price
        SpawnPlot(_plots[id]);
        NameDeed(_plots[id]);
        NotifyPlotsChanged();

        result.plotId = id;
        result.message = Acore::StringFormat("Saved plot {} ({}).{}", id, plot.name,
            DescribeServiceNpcs(plot.mapId, plot.corners));
        return result;
    }

    PlotDelete PlotMgr::DeletePlot(uint32 id, bool force)
    {
        PlotDelete result;
        auto const itr = _plots.find(id);
        if (itr == _plots.end())
        {
            result.message = "No such plot.";
            return result;
        }

        std::string const name = itr->second.name;
        uint32 const objects = CountPlotObjects(id);
        if (!force && (IsPlotSold(id) || objects))
        {
            result.needForce = true;
            result.message = Acore::StringFormat("Plot {} ({}) is {} and has {} placed object(s).", id, name,
                IsPlotSold(id) ? "owned" : "not owned", objects);
            return result;
        }

        RemovePlotObjects(id);
        ForgetDeed(id);    // while the plot still exists
        CharacterDatabase.DirectExecute("DELETE FROM mod_land_plot WHERE id = {}", id);
        DespawnMarkers(_markers[id], _beaconLinks);
        _markers.erase(id);
        _plots.erase(itr);
        NotifyPlotsChanged();

        result.ok = true;
        result.message = Acore::StringFormat("Deleted plot {} ({}).", id, name);
        return result;
    }
}
