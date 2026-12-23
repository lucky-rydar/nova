#include "LandPlotMgr.h"
#include "Chat.h"
#include "Config.h"
#include "DatabaseEnv.h"
#include "Log.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "StringFormat.h"

namespace LandPlots
{
    namespace
    {
        // Quest ids reserved by this module (see data/sql/db-world).
        constexpr uint32 QUEST_FIRST = 30000;
        constexpr uint32 QUEST_LAST = 30099;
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

    void PlotMgr::LoadPlots()
    {
        _plots.clear();

        if (QueryResult result = WorldDatabase.Query("SELECT id, name, map, quest_id, poi_id FROM land_plot"))
        {
            do
            {
                Field* fields = result->Fetch();
                Plot plot;
                plot.id = fields[0].Get<uint32>();
                plot.name = fields[1].Get<std::string>();
                plot.mapId = fields[2].Get<uint32>();
                plot.questId = fields[3].Get<uint32>();
                plot.poiId = fields[4].Get<uint32>();

                if (GetPolygon(plot).size() < 3)
                {
                    LOG_ERROR("module", "mod-land-plots: plot {} has no polygon (quest {}, poi {}), skipped. "
                        "Is QuestPOI.Enabled=1?", plot.id, plot.questId, plot.poiId);
                    continue;
                }

                _plots[plot.id] = plot;
            } while (result->NextRow());
        }

        _beacons.clear();
        if (QueryResult result = WorldDatabase.Query("SELECT guid, next_guid FROM land_plot_beacon"))
        {
            do
            {
                Field* fields = result->Fetch();
                _beacons[fields[0].Get<uint32>()] = fields[1].Get<uint32>();
            } while (result->NextRow());
        }

        LoadConfig();
        LOG_INFO("server.loading", ">> mod-land-plots: loaded {} plots", _plots.size());
    }

    Plot const* PlotMgr::GetPlot(uint32 id) const
    {
        auto const itr = _plots.find(id);
        return itr != _plots.end() ? &itr->second : nullptr;
    }

    uint32 PlotMgr::GetNextBeacon(uint32 spawnId) const
    {
        auto const itr = _beacons.find(spawnId);
        return itr != _beacons.end() ? itr->second : 0;
    }

    Polygon PlotMgr::GetPolygon(Plot const& plot) const
    {
        Polygon polygon;
        if (QuestPOIVector const* pois = sObjectMgr->GetQuestPOIVector(plot.questId))
            for (QuestPOI const& poi : *pois)
                if (poi.Id == plot.poiId)
                    for (QuestPOIPoint const& point : poi.points)
                        polygon.push_back({ double(point.x), double(point.y) });

        return polygon;
    }

    Plot const* PlotMgr::FindPlotAt(uint32 mapId, float x, float y) const
    {
        for (auto const& [id, plot] : _plots)
            if (plot.mapId == mapId && Contains(GetPolygon(plot), { x, y }))
                return &plot;

        return nullptr;
    }

    bool ShowQuest(Player* player, uint32 questId)
    {
        ChatHandler chat(player->GetSession());
        Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
        if (!quest || questId < QUEST_FIRST || questId > QUEST_LAST)
        {
            chat.SendSysMessage("That land map does not exist.");
            return false;
        }

        if (player->FindQuestSlot(questId) < MAX_QUEST_LOG_SIZE)
        {
            chat.SendSysMessage("That land map is already in your quest log.");
            return false;
        }

        // CanAddQuest reports a full log to the client itself.
        if (!player->SatisfyQuestLog(true) || !player->CanAddQuest(quest, true))
            return false;

        player->AddQuest(quest, nullptr);
        chat.PSendSysMessage("Added \"{}\" to your quest log. Open the world map to see it.", quest->GetTitle());
        return true;
    }

    uint32 HideQuests(Player* player)
    {
        uint32 removed = 0;
        for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
        {
            uint32 const questId = player->GetQuestSlotQuestId(slot);
            if (questId < QUEST_FIRST || questId > QUEST_LAST)
                continue;

            player->SetQuestSlot(slot, 0);
            player->AbandonQuest(questId);
            player->RemoveActiveQuest(questId);
            ++removed;
        }

        return removed;
    }
}
