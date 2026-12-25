// Ownership of plots. A plot belongs to whoever has its deed item in bags or bank; mod_land_deed
// records which item instance that is. No record means the plot is for sale.

#include "LandDeed.h"
#include "DatabaseEnv.h"
#include "Item.h"
#include "LandBuild.h"
#include "LandDeedRules.h"
#include "LandPlotApi.h"
#include "LandPlotMgr.h"
#include "Log.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "StringFormat.h"
#include "WorldScript.h"
#include <mutex>
#include <shared_mutex>
#include <unordered_map>

namespace LandPlots
{
    namespace
    {
        constexpr uint32 RECONCILE_MS = 60000;

        // Plot id to item guid of its deed. Read by map threads, written by the world thread.
        std::unordered_map<uint32, ObjectGuid::LowType> deeds;
        std::shared_mutex deedLock;

        ObjectGuid::LowType GetDeedGuid(uint32 plotId)
        {
            std::shared_lock<std::shared_mutex> guard(deedLock);
            auto const itr = deeds.find(plotId);
            return itr != deeds.end() ? itr->second : 0;
        }

        uint32 GetDeedEntry(Plot const& plot)
        {
            return DEED_ITEMS[plot.slot];
        }

        void SetDeedText(uint32 itemEntry, std::string const& name)
        {
            // Item queries are answered from the in-memory template, so no SQL is needed.
            if (ItemTemplate const* proto = sObjectMgr->GetItemTemplate(itemEntry))
                const_cast<ItemTemplate*>(proto)->Name1 = name;
            else
                LOG_ERROR("module", "mod-land-plots: deed item {} is missing from item_template.", itemEntry);
        }

        void EraseDeed(uint32 plotId)
        {
            {
                std::unique_lock<std::shared_mutex> guard(deedLock);
                deeds.erase(plotId);
            }

            CharacterDatabase.Execute("DELETE FROM mod_land_deed WHERE plot_id = {}", plotId);
        }

        // Releases plots whose deed was destroyed: its item_instance row is gone and no online player
        // has it in memory. A deed destroyed but not saved yet keeps its row, so it is released later.
        void ReconcileDeeds()
        {
            // The record is written in the same transaction as the item, so they cannot be seen apart.
            QueryResult result = CharacterDatabase.Query("SELECT d.plot_id, d.item_guid FROM mod_land_deed d "
                "LEFT JOIN item_instance i ON i.guid = d.item_guid WHERE i.guid IS NULL");
            if (!result)
                return;

            do
            {
                Field* fields = result->Fetch();
                uint32 const plotId = fields[0].Get<uint32>();
                ObjectGuid::LowType const itemGuid = fields[1].Get<uint32>();
                if (GetDeedGuid(plotId) != itemGuid)
                    continue;

                bool carried = false;
                for (auto const& [guid, player] : ObjectAccessor::GetPlayers())
                    if (player->GetItemByGuid(ObjectGuid(HighGuid::Item, itemGuid)))
                        carried = true;

                if (carried)
                    continue;

                EraseDeed(plotId);
                NotifyPlotsChanged();
                LOG_INFO("module", "mod-land-plots: the deed of plot {} was destroyed, the plot is for sale.", plotId);
            } while (result->NextRow());
        }

        // Puts a new deed into the player's bags, takes the money and records it in one transaction.
        DeedResult IssueDeed(Player* player, Plot const& plot, uint32 price)
        {
            uint32 const entry = GetDeedEntry(plot);
            ItemPosCountVec dest;
            InventoryResult const result = player->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, entry, 1);
            if (result != EQUIP_ERR_OK)
            {
                player->SendEquipError(result, nullptr, nullptr, entry);
                return { false, "Make room in your bags first." };
            }

            Item* deed = player->StoreNewItem(dest, entry, true);
            if (!deed)
                return { false, "The deed could not be created." };

            if (price)
                player->ModifyMoney(-int32(price));

            player->SendNewItem(deed, 1, true, false);

            ObjectGuid::LowType const itemGuid = deed->GetGUID().GetCounter();
            {
                std::unique_lock<std::shared_mutex> guard(deedLock);
                deeds[plot.id] = itemGuid;
            }

            CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
            player->SaveInventoryAndGoldToDB(trans);
            trans->Append("DELETE FROM mod_land_deed WHERE plot_id = {}", plot.id);
            trans->Append("INSERT INTO mod_land_deed (plot_id, item_guid) VALUES ({}, {})", plot.id, itemGuid);
            CharacterDatabase.CommitTransaction(trans);

            LOG_INFO("module", "mod-land-plots: {} got the deed of plot {} (item {}) for {} copper.",
                player->GetGUID().ToString(), plot.id, itemGuid, price);

            NotifyPlotsChanged();
            return { true, Acore::StringFormat("You now own {}. Right click the deed to manage what you build there.",
                plot.name) };
        }
    }

    bool IsDeedItem(uint32 itemEntry)
    {
        return DeedSlot(itemEntry) >= 0;
    }

    uint32 GetDeedPlotId(Item const* item)
    {
        int const slot = DeedSlot(item->GetEntry());
        if (slot < 0)
            return 0;

        Plot const* plot = sLandPlotMgr->GetPlotBySlot(slot);
        return plot && GetDeedGuid(plot->id) == item->GetGUID().GetCounter() ? plot->id : 0;
    }

    bool HoldsDeed(Player* player, uint32 plotId)
    {
        ObjectGuid::LowType const itemGuid = GetDeedGuid(plotId);
        if (!itemGuid)
            return false;

        Item const* item = player->GetItemByGuid(ObjectGuid(HighGuid::Item, itemGuid));
        return item && GetDeedPlotId(item) == plotId;
    }

    bool IsPlotFrozen(uint32 plotId)
    {
        Plot const* plot = sLandPlotMgr->GetPlot(plotId);
        ObjectGuid::LowType const itemGuid = GetDeedGuid(plotId);
        if (!plot || !itemGuid)
            return true;

        // Every move between bags, mail, auction and guild bank is saved at once. A wrapped deed
        // has the entry of the wrapping and counts as held by nobody.
        return !CharacterDatabase.Query("SELECT 1 FROM character_inventory c JOIN item_instance i ON i.guid = c.item "
            "WHERE c.item = {} AND i.itemEntry = {}", itemGuid, GetDeedEntry(*plot));
    }

    std::set<uint32> GetCarriedDeedPlots()
    {
        std::set<uint32> carried;
        QueryResult result = CharacterDatabase.Query("SELECT d.plot_id, d.item_guid, i.itemEntry FROM mod_land_deed d "
            "JOIN character_inventory c ON c.item = d.item_guid JOIN item_instance i ON i.guid = c.item");
        if (!result)
            return carried;

        do
        {
            Field* fields = result->Fetch();
            Plot const* plot = sLandPlotMgr->GetPlot(fields[0].Get<uint32>());
            if (plot && GetDeedGuid(plot->id) == fields[1].Get<uint32>()
                && GetDeedEntry(*plot) == fields[2].Get<uint32>())
                carried.insert(plot->id);
        } while (result->NextRow());

        return carried;
    }

    bool IsPlotSold(uint32 plotId)
    {
        return GetDeedGuid(plotId) != 0;
    }

    void ForgetDeed(uint32 plotId)
    {
        if (Plot const* plot = sLandPlotMgr->GetPlot(plotId))
            SetDeedText(GetDeedEntry(*plot), "Void Deed");

        EraseDeed(plotId);
    }

    void NameDeed(Plot const& plot)
    {
        SetDeedText(GetDeedEntry(plot), "Deed: " + plot.name);
    }

    void LoadDeeds()
    {
        for (uint32 const entry : DEED_ITEMS)
            SetDeedText(entry, "Void Deed");

        for (auto const& [id, plot] : sLandPlotMgr->GetPlots())
            NameDeed(plot);

        if (QueryResult result = CharacterDatabase.Query("SELECT plot_id, item_guid FROM mod_land_deed"))
        {
            do
            {
                Field* fields = result->Fetch();
                uint32 const plotId = fields[0].Get<uint32>();
                if (!sLandPlotMgr->GetPlot(plotId))
                {
                    LOG_WARN("module", "mod-land-plots: plot {} has a deed record but is not loaded.", plotId);
                    continue;
                }

                std::unique_lock<std::shared_mutex> guard(deedLock);
                deeds[plotId] = fields[1].Get<uint32>();
            } while (result->NextRow());
        }

        // Before any new item can get the guid of a destroyed deed.
        ReconcileDeeds();
    }

    DeedResult BuyPlot(Player* player, Plot const& plot)
    {
        ReconcileDeeds();
        if (IsPlotSold(plot.id))
            return { false, "This plot already has an owner." };

        if (plot.price > uint32(MAX_MONEY_AMOUNT) || !player->HasEnoughMoney(plot.price))
            return { false, "You do not have enough money." };

        return IssueDeed(player, plot, plot.price);
    }

    DeedResult GrantDeed(Player* player, Plot const& plot)
    {
        return IssueDeed(player, plot, 0);
    }
}

class land_deed_world : public WorldScript
{
public:
    land_deed_world() : WorldScript("land_deed_world", { WORLDHOOK_ON_UPDATE }) { }

    // Runs on the world thread after the maps have updated.
    void OnUpdate(uint32 diff) override
    {
        _elapsed += diff;
        if (_elapsed < LandPlots::RECONCILE_MS)
            return;

        _elapsed = 0;
        LandPlots::ReconcileDeeds();
    }

private:
    uint32 _elapsed = 0;
};

void AddLandDeedScripts()
{
    new land_deed_world();
}
