#include "LandPlotMgr.h"
#include "Chat.h"
#include "Config.h"
#include "CreatureData.h"
#include "DatabaseEnv.h"
#include "LandBuild.h"
#include "LandDeed.h"
#include "LandPlotLayout.h"
#include "LandPlotRules.h"
#include "LandPlotZones.h"
#include "Log.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "StringFormat.h"
#include "World.h"
#include <cmath>
#include <vector>

namespace LandPlots
{
    namespace
    {
        // Quest ids reserved by this module, pre-seeded in data/sql/db-world.
        constexpr uint32 QUEST_FIRST = 30000;
        constexpr uint32 QUEST_LAST = 30099;

        void RemoveQuest(Player* player, uint16 slot, uint32 questId)
        {
            player->SetQuestSlot(slot, 0);
            player->AbandonQuest(questId);
            player->RemoveActiveQuest(questId);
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
                plot.questId = fields[4].Get<uint32>();
                plot.corners = ParseCorners(fields[5].Get<std::string>());
                plot.sign = { fields[6].Get<float>(), fields[7].Get<float>() };

                if (plot.corners.size() < MIN_CORNERS || !IsLandQuest(plot.questId))
                {
                    LOG_ERROR("module", "mod-land-plots: plot {} has bad corners or quest id, skipped.", plot.id);
                    continue;
                }

                _plots[plot.id] = plot;
            } while (result->NextRow());
        }

        LoadConfig();
        SyncQuestPoi();
        for (auto const& [id, plot] : _plots)
            SpawnPlot(plot);

        LoadDeeds();

        LOG_INFO("server.loading", ">> mod-land-plots: loaded {} plots", _plots.size());
    }

    void PlotMgr::SpawnPlot(Plot const& plot)
    {
        _markers[plot.id] = SpawnMarkers(plot.mapId, BoundaryBeacons(plot.corners, true), &plot.sign, _beaconLinks);
    }

    // Rewrites this module's rows of the world's quest POI tables and has the core read them again.
    void PlotMgr::SyncQuestPoi() const
    {
        WorldDatabaseTransaction trans = WorldDatabase.BeginTransaction();
        trans->Append("DELETE FROM quest_poi WHERE QuestID BETWEEN {} AND {}", QUEST_FIRST, QUEST_LAST);
        trans->Append("DELETE FROM quest_poi_points WHERE QuestID BETWEEN {} AND {}", QUEST_FIRST, QUEST_LAST);
        for (auto const& [id, plot] : _plots)
        {
            uint32 const worldMapArea = FindWorldMapArea(plot.mapId, plot.zoneId);
            if (!worldMapArea)
            {
                LOG_ERROR("module", "mod-land-plots: zone {} of plot {} has no world map.", plot.zoneId, id);
                continue;
            }

            trans->Append("INSERT INTO quest_poi (QuestID, id, ObjectiveIndex, MapID, WorldMapAreaId, Floor, "
                "Priority, Flags) VALUES ({}, 0, 0, {}, {}, 0, 0, 1)", plot.questId, plot.mapId, worldMapArea);
            for (std::size_t n = 0; n < plot.corners.size(); ++n)
                trans->Append("INSERT INTO quest_poi_points (QuestID, Idx1, Idx2, X, Y) VALUES ({}, 0, {}, {}, {})",
                    plot.questId, n, std::lround(plot.corners[n].x), std::lround(plot.corners[n].y));
        }

        WorldDatabase.DirectCommitTransaction(trans);

        if (!sWorld->getBoolConfig(CONFIG_QUEST_POI_ENABLED))
            LOG_WARN("module", "mod-land-plots: QuestPOI.Enabled=0, plots will not show on the world map.");

        sObjectMgr->LoadQuestPOI();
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

    Plot const* PlotMgr::GetPlotByQuest(uint32 questId) const
    {
        for (auto const& [id, plot] : _plots)
            if (plot.questId == questId)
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

    std::string PlotMgr::CheckPolygon(uint32 mapId, Polygon const& polygon) const
    {
        std::vector<NamedPolygon> others;
        for (auto const& [id, plot] : _plots)
            if (plot.mapId == mapId)
                others.push_back({ plot.name, plot.corners });

        return ValidatePlot(polygon, others);
    }

    uint32 PlotMgr::FindFreeQuest() const
    {
        for (uint32 questId = QUEST_FIRST; questId <= QUEST_LAST; ++questId)
            if (!GetPlotByQuest(questId))
                return questId;

        return 0;
    }

    std::string PlotMgr::CreateDraft(Player* player, std::string const& name)
    {
        if (!IsValidPlotName(name))
            return "Usage: .plot create <name> (up to 60 characters, no '|').";

        auto const [itr, added] = _drafts.try_emplace(player->GetGUID());
        if (!added)
            return Acore::StringFormat("You are already drafting \"{}\". Use .plot save or .plot cancel.",
                itr->second.name);

        itr->second.name = name;
        return Acore::StringFormat("Drafting \"{}\". Walk the boundary and use .plot point at every corner, "
            "then .plot save. The sign stands near the first corner.", name);
    }

    std::string PlotMgr::AddDraftPoint(Player* player)
    {
        auto const itr = _drafts.find(player->GetGUID());
        if (itr == _drafts.end())
            return "No draft. Start one with .plot create <name>.";

        Draft& draft = itr->second;
        if (draft.corners.size() >= MAX_CORNERS)
            return "A plot can have at most 32 points.";

        Map* map = player->GetMap();
        uint32 const zoneId = map->GetZoneId(player->GetPhaseMask(), player->GetPositionX(), player->GetPositionY(),
            player->GetPositionZ());
        Point const point{ std::round(player->GetPositionX()), std::round(player->GetPositionY()) };

        if (draft.corners.empty())
        {
            if (map->Instanceable() || !FindWorldMapArea(map->GetId(), zoneId))
                return "This zone has no world map, plots cannot be created here.";

            draft.mapId = map->GetId();
            draft.zoneId = zoneId;
        }
        else if (draft.mapId != map->GetId())
            return "The draft was started on another map.";
        else if (std::hypot(point.x - draft.corners.back().x, point.y - draft.corners.back().y) < MIN_EDGE)
            return "Too close to the previous point.";

        draft.corners.push_back(point);
        ShowDraft(draft);

        std::string message = Acore::StringFormat("Point {} added at x {}, y {}.", draft.corners.size(),
            std::lround(point.x), std::lround(point.y));
        if (draft.corners.size() >= MIN_CORNERS)
        {
            std::string const problem = CheckPolygon(draft.mapId, draft.corners);
            if (!problem.empty())
                message += " Cannot be saved yet: " + problem;
        }

        return message;
    }

    std::string PlotMgr::UndoDraftPoint(Player* player)
    {
        auto const itr = _drafts.find(player->GetGUID());
        if (itr == _drafts.end() || itr->second.corners.empty())
            return "Nothing to undo.";

        itr->second.corners.pop_back();
        ShowDraft(itr->second);
        return Acore::StringFormat("Last point removed, {} left.", itr->second.corners.size());
    }

    // Respawns the boundary preview of a draft.
    void PlotMgr::ShowDraft(Draft& draft)
    {
        DespawnMarkers(draft.markers, _beaconLinks);
        bool const closed = draft.corners.size() >= MIN_CORNERS;
        draft.markers = SpawnMarkers(draft.mapId, BoundaryBeacons(draft.corners, closed), nullptr, _beaconLinks);
    }

    std::string PlotMgr::CancelDraft(ObjectGuid guid)
    {
        auto const itr = _drafts.find(guid);
        if (itr == _drafts.end())
            return "No draft to cancel.";

        DespawnMarkers(itr->second.markers, _beaconLinks);
        _drafts.erase(itr);
        return "Draft discarded.";
    }

    std::string PlotMgr::SaveDraft(Player* player)
    {
        auto const itr = _drafts.find(player->GetGUID());
        if (itr == _drafts.end())
            return "No draft. Start one with .plot create <name>.";

        Draft& draft = itr->second;
        std::string const problem = CheckPolygon(draft.mapId, draft.corners);
        if (!problem.empty())
            return "Not saved. " + problem;

        uint32 const questId = FindFreeQuest();
        if (!questId)
            return "Not saved. All 100 plot slots are in use.";

        Plot plot;
        plot.name = draft.name;
        plot.mapId = draft.mapId;
        plot.zoneId = draft.zoneId;
        plot.questId = questId;
        plot.corners = draft.corners;
        plot.sign = SignPosition(draft.corners);

        std::string name = plot.name;
        CharacterDatabase.EscapeString(name);
        CharacterDatabase.DirectExecute("INSERT INTO mod_land_plot (name, map, zone, quest_id, corners, sign_x, "
            "sign_y) VALUES ('{}', {}, {}, {}, '{}', {}, {})", name, plot.mapId, plot.zoneId, plot.questId,
            FormatCorners(plot.corners), plot.sign.x, plot.sign.y);

        QueryResult result = CharacterDatabase.Query("SELECT id FROM mod_land_plot WHERE quest_id = {}", questId);
        if (!result)
            return "Not saved, database error. See the server log.";

        plot.id = result->Fetch()[0].Get<uint32>();
        DespawnMarkers(draft.markers, _beaconLinks);
        _drafts.erase(itr);

        uint32 const id = plot.id;
        _plots[id] = plot;
        LoadConfig();    // sets the price
        SpawnPlot(_plots[id]);
        NameDeed(_plots[id]);
        SyncQuestPoi();

        return Acore::StringFormat("Saved plot {} ({}).{}", id, plot.name,
            DescribeServiceNpcs(plot.mapId, plot.corners));
    }

    std::string PlotMgr::DeletePlot(uint32 id, bool force)
    {
        auto const itr = _plots.find(id);
        if (itr == _plots.end())
            return "No such plot. Use .plot list";

        std::string const name = itr->second.name;
        uint32 const questId = itr->second.questId;

        uint32 const objects = CountPlotObjects(id);
        if (!force && (IsPlotSold(id) || objects))
            return Acore::StringFormat("Plot {} ({}) is {} and has {} placed object(s). Use .plot delete {} force "
                "to delete it anyway.", id, name, IsPlotSold(id) ? "owned" : "not owned", objects, id);

        RemovePlotObjects(id);
        ForgetDeed(id);    // while the plot still exists
        CharacterDatabase.DirectExecute("DELETE FROM mod_land_plot WHERE id = {}", id);
        DespawnMarkers(_markers[id], _beaconLinks);
        _markers.erase(id);
        _plots.erase(itr);
        SyncQuestPoi();

        // Offline players lose the map at their next login.
        for (auto const& [guid, player] : ObjectAccessor::GetPlayers())
        {
            uint16 const slot = player->FindQuestSlot(questId);
            if (slot < MAX_QUEST_LOG_SIZE)
                RemoveQuest(player, slot, questId);
        }

        return Acore::StringFormat("Deleted plot {} ({}).", id, name);
    }

    bool IsLandQuest(uint32 questId)
    {
        return questId >= QUEST_FIRST && questId <= QUEST_LAST;
    }

    bool ShowQuest(Player* player, Plot const& plot)
    {
        ChatHandler chat(player->GetSession());
        Quest const* quest = sObjectMgr->GetQuestTemplate(plot.questId);
        if (!quest)
        {
            chat.SendSysMessage("That land map does not exist.");
            return false;
        }

        if (player->FindQuestSlot(plot.questId) < MAX_QUEST_LOG_SIZE)
        {
            chat.SendSysMessage("That land map is already in your quest log.");
            return false;
        }

        // CanAddQuest reports a full log to the client itself.
        if (!player->SatisfyQuestLog(true) || !player->CanAddQuest(quest, true))
            return false;

        player->AddQuest(quest, nullptr);
        chat.PSendSysMessage("Added \"{}\" ({}) to your quest log. Open the world map to see it.", quest->GetTitle(),
            plot.name);
        return true;
    }

    uint32 HideQuests(Player* player)
    {
        uint32 removed = 0;
        for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
        {
            uint32 const questId = player->GetQuestSlotQuestId(slot);
            if (!IsLandQuest(questId))
                continue;

            RemoveQuest(player, slot, questId);
            ++removed;
        }

        return removed;
    }

    void RemoveStaleQuests(Player* player)
    {
        for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
        {
            uint32 const questId = player->GetQuestSlotQuestId(slot);
            if (IsLandQuest(questId) && !sLandPlotMgr->GetPlotByQuest(questId))
                RemoveQuest(player, slot, questId);
        }
    }
}
