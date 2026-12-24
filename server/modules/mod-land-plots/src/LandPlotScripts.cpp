#include "Chat.h"
#include "CommandScript.h"
#include "Creature.h"
#include "CreatureScript.h"
#include "GameObjectScript.h"
#include "LandBuild.h"
#include "LandDeed.h"
#include "LandPlotMgr.h"
#include "Map.h"
#include "ObjectMgr.h"
#include "PassiveAI.h"
#include "Player.h"
#include "PlayerScript.h"
#include "ScriptedGossip.h"
#include "StringFormat.h"
#include "WorldScript.h"

using namespace Acore::ChatCommands;

namespace
{
    constexpr uint32 NPC_TEXT_REGISTRY = 900000;
    constexpr uint32 NPC_TEXT_SIGN = 900001;
    constexpr uint32 NPC_TEXT_SIGN_SOLD = 900002;

    constexpr uint32 SENDER_SHOW = 1;    // action: plot id
    constexpr uint32 SENDER_HIDE = 2;
    constexpr uint32 SENDER_PAGE = 3;    // action: number of plots to skip
    constexpr uint32 SENDER_PLOT = 4;    // action: plot id
    constexpr uint32 SENDER_BUY = 5;     // action: plot id
    constexpr uint32 SENDER_HAMMER = 6;

    // A gossip menu holds 32 items at most.
    constexpr uint32 PLOTS_PER_PAGE = 25;

    constexpr uint32 PRESENCE_CHECK_MS = 500;

    // Which plot the player was in at the last check. Lives on the Player object.
    struct PlotPresence : DataMap::Base
    {
        uint32 PlotId = 0;
        uint32 Elapsed = 0;
    };

    std::string FormatMoney(uint32 copper)
    {
        return Acore::StringFormat("{}g {}s {}c", copper / GOLD, (copper % GOLD) / SILVER, copper % SILVER);
    }

    // "for sale", "yours" or "owned", with the price of an unsold plot.
    std::string DescribeStatus(Player* player, LandPlots::Plot const& plot)
    {
        if (!LandPlots::IsPlotSold(plot.id))
            return "for sale, " + FormatMoney(plot.price);

        return LandPlots::HoldsDeed(player, plot.id) ? "yours" : "owned";
    }

    bool HoldsAnyDeed(Player* player)
    {
        for (auto const& [id, plot] : sLandPlotMgr->GetPlots())
            if (LandPlots::HoldsDeed(player, id))
                return true;

        return false;
    }
}

class land_plots_world : public WorldScript
{
public:
    land_plots_world() : WorldScript("land_plots_world", { WORLDHOOK_ON_AFTER_CONFIG_LOAD, WORLDHOOK_ON_STARTUP }) { }

    void OnAfterConfigLoad(bool reload) override
    {
        if (reload)
            sLandPlotMgr->LoadConfig();
    }

    // Runs after quest_poi has been loaded.
    void OnStartup() override { sLandPlotMgr->LoadPlots(); }
};

class land_plots_player : public PlayerScript
{
public:
    land_plots_player() : PlayerScript("land_plots_player",
        { PLAYERHOOK_ON_LOGIN, PLAYERHOOK_ON_LOGOUT, PLAYERHOOK_ON_UPDATE }) { }

    void OnPlayerLogin(Player* player) override { LandPlots::RemoveStaleQuests(player); }

    void OnPlayerLogout(Player* player) override { sLandPlotMgr->CancelDraft(player->GetGUID()); }

    void OnPlayerUpdate(Player* player, uint32 diff) override
    {
        if (!sLandPlotMgr->IsEnabled() || !sLandPlotMgr->IsAnnounceEnabled())
            return;

        PlotPresence* presence = player->CustomData.GetDefault<PlotPresence>("mod-land-plots");
        presence->Elapsed += diff;
        if (presence->Elapsed < PRESENCE_CHECK_MS)
            return;

        presence->Elapsed = 0;
        LandPlots::Plot const* plot = sLandPlotMgr->FindPlotAt(player->GetMapId(), player->GetPositionX(),
            player->GetPositionY());
        uint32 const plotId = plot ? plot->id : 0;
        if (plotId == presence->PlotId)
            return;

        ChatHandler chat(player->GetSession());
        if (LandPlots::Plot const* left = sLandPlotMgr->GetPlot(presence->PlotId))
            Announce(chat, Acore::StringFormat("You left {}.", left->name));

        if (plot)
            Announce(chat, Acore::StringFormat("You entered {}.", plot->name));

        presence->PlotId = plotId;
    }

private:
    // Both in the middle of the screen and in the chat window.
    static void Announce(ChatHandler& chat, std::string const& text)
    {
        chat.SendNotification(std::string_view(text));
        chat.SendSysMessage(text);
    }
};

class npc_land_registry : public CreatureScript
{
public:
    npc_land_registry() : CreatureScript("npc_land_registry") { }

    bool OnGossipHello(Player* player, Creature* creature) override
    {
        ShowMenu(player, creature, 0);
        return true;
    }

    bool OnGossipSelect(Player* player, Creature* creature, uint32 sender, uint32 action) override
    {
        if (sender == SENDER_PAGE && sLandPlotMgr->IsEnabled())
        {
            ShowMenu(player, creature, action);
            return true;
        }

        if (sender == SENDER_PLOT && sLandPlotMgr->IsEnabled())
        {
            if (LandPlots::Plot const* plot = sLandPlotMgr->GetPlot(action))
            {
                ShowPlotMenu(player, creature, *plot);
                return true;
            }
        }

        CloseGossipMenuFor(player);
        if (!sLandPlotMgr->IsEnabled())
            return true;

        ChatHandler chat(player->GetSession());
        if (sender == SENDER_HIDE)
            LandPlots::HideQuests(player);
        else if (sender == SENDER_HAMMER)
        {
            if (HoldsAnyDeed(player) && !LandPlots::GiveBuilderHammer(player))
                chat.SendSysMessage("Make room in your bags first.");
        }
        else if (LandPlots::Plot const* plot = sLandPlotMgr->GetPlot(action))
        {
            if (sender == SENDER_SHOW)
                LandPlots::ShowQuest(player, *plot);
            else if (sender == SENDER_BUY)
                chat.SendSysMessage(LandPlots::BuyPlot(player, *plot));
        }

        return true;
    }

private:
    static void ShowPlotMenu(Player* player, Creature* creature, LandPlots::Plot const& plot)
    {
        ClearGossipMenuFor(player);
        ChatHandler(player->GetSession()).PSendSysMessage("{}: {}.", plot.name, DescribeStatus(player, plot));
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Show it on my map", SENDER_SHOW, plot.id);
        if (!LandPlots::IsPlotSold(plot.id))
            AddGossipItemFor(player, GOSSIP_ICON_MONEY_BAG,
                Acore::StringFormat("Buy it for {}", FormatMoney(plot.price)), SENDER_BUY, plot.id,
                Acore::StringFormat("Buy {}?", plot.name), plot.price, false);

        AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Back to the list", SENDER_PAGE, 0);
        SendGossipMenuFor(player, NPC_TEXT_REGISTRY, creature);
    }

    static void ShowMenu(Player* player, Creature* creature, uint32 skip)
    {
        ClearGossipMenuFor(player);
        if (sLandPlotMgr->IsEnabled())
        {
            if (!player->HasItemCount(LandPlots::BUILDER_HAMMER_ITEM, 1, true) && HoldsAnyDeed(player))
                AddGossipItemFor(player, GOSSIP_ICON_CHAT, "I lost my Builder's Hammer", SENDER_HAMMER, 0);

            uint32 index = 0;
            for (auto const& [id, plot] : sLandPlotMgr->GetPlots())
            {
                if (index >= skip && index < skip + PLOTS_PER_PAGE)
                    AddGossipItemFor(player, GOSSIP_ICON_CHAT,
                        Acore::StringFormat("{}: {}", plot.name, DescribeStatus(player, plot)), SENDER_PLOT, id);
                ++index;
            }

            if (index > skip + PLOTS_PER_PAGE)
                AddGossipItemFor(player, GOSSIP_ICON_CHAT, "More plots", SENDER_PAGE, skip + PLOTS_PER_PAGE);

            if (skip)
                AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Back to the first plots", SENDER_PAGE, 0);

            AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Remove all land maps from my quest log", SENDER_HIDE, 0);
        }

        SendGossipMenuFor(player, NPC_TEXT_REGISTRY, creature);
    }
};

// An invisible creature that draws a beam to the next one along the boundary.
// The beam is only two client-visible fields; no spell is actually cast.
struct npc_land_beaconAI : public NullCreatureAI
{
    explicit npc_land_beaconAI(Creature* creature) : NullCreatureAI(creature)
    {
        // Keeps the client from dropping a beacon to the bottom when it sits on water.
        me->SetDisableGravity(true);
    }

    void UpdateAI(uint32 diff) override
    {
        if (_timer > diff)
        {
            _timer -= diff;
            return;
        }

        _timer = 2000;
        uint32 spell = sLandPlotMgr->GetBeamSpell();
        ObjectGuid target;
        auto const& store = me->GetMap()->GetCreatureBySpawnIdStore();
        auto const itr = store.find(sLandPlotMgr->GetNextBeacon(me->GetSpawnId()));
        if (itr != store.end())
            target = itr->second->GetGUID();

        if (!target)
            spell = 0;

        me->SetGuidValue(UNIT_FIELD_CHANNEL_OBJECT, spell ? target : ObjectGuid::Empty);
        me->SetUInt32Value(UNIT_CHANNEL_SPELL, spell);
    }

private:
    uint32 _timer = 1000;
};

class npc_land_beacon : public CreatureScript
{
public:
    npc_land_beacon() : CreatureScript("npc_land_beacon") { }

    CreatureAI* GetAI(Creature* creature) const override { return new npc_land_beaconAI(creature); }
};

class go_land_plot_sign : public GameObjectScript
{
public:
    go_land_plot_sign() : GameObjectScript("go_land_plot_sign") { }

    bool OnGossipHello(Player* player, GameObject* go) override
    {
        LandPlots::Plot const* plot = sLandPlotMgr->GetPlotBySign(go->GetSpawnId());
        if (!plot || !sLandPlotMgr->IsEnabled())
            return true;

        ClearGossipMenuFor(player);
        ChatHandler chat(player->GetSession());
        chat.PSendSysMessage("{}: {}.", plot->name, DescribeStatus(player, *plot));
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Show this plot on my map", SENDER_SHOW, plot->id);
        SendGossipMenuFor(player, LandPlots::IsPlotSold(plot->id) ? NPC_TEXT_SIGN_SOLD : NPC_TEXT_SIGN,
            go->GetGUID());
        return true;
    }

    bool OnGossipSelect(Player* player, GameObject* /*go*/, uint32 sender, uint32 action) override
    {
        CloseGossipMenuFor(player);
        LandPlots::Plot const* plot = sLandPlotMgr->GetPlot(action);
        if (plot && sender == SENDER_SHOW && sLandPlotMgr->IsEnabled())
            LandPlots::ShowQuest(player, *plot);

        return true;
    }
};

class land_plots_commandscript : public CommandScript
{
public:
    land_plots_commandscript() : CommandScript("land_plots_commandscript") { }

    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable plotTable =
        {
            { "where",  HandleWhere,  SEC_PLAYER, Console::No },
            { "list",   HandleList,   SEC_PLAYER, Console::Yes },
            { "show",   HandleShow,   SEC_PLAYER, Console::No },
            { "hide",   HandleHide,   SEC_PLAYER, Console::No },
            { "create", HandleCreate, SEC_GAMEMASTER, Console::No },
            { "point",  HandlePoint,  SEC_GAMEMASTER, Console::No },
            { "undo",   HandleUndo,   SEC_GAMEMASTER, Console::No },
            { "cancel", HandleCancel, SEC_GAMEMASTER, Console::No },
            { "save",   HandleSave,   SEC_GAMEMASTER, Console::No },
            { "delete", HandleDelete, SEC_GAMEMASTER, Console::Yes },
            { "deed",   HandleDeed,   SEC_GAMEMASTER, Console::No },
        };

        static ChatCommandTable commandTable =
        {
            { "plot", plotTable },
        };
        return commandTable;
    }

    static bool HandleWhere(ChatHandler* handler)
    {
        Player* player = handler->GetPlayer();
        float const x = player->GetPositionX();
        float const y = player->GetPositionY();
        LandPlots::Plot const* plot = sLandPlotMgr->FindPlotAt(player->GetMapId(), x, y);
        std::string const where = plot ? Acore::StringFormat("Inside plot {} ({}).", plot->id, plot->name)
            : std::string("Not inside any plot.");
        handler->PSendSysMessage("Position: map {}, x {:.1f}, y {:.1f}. {}", player->GetMapId(), x, y, where);
        return true;
    }

    static bool HandleList(ChatHandler* handler)
    {
        Player* player = handler->IsConsole() ? nullptr : handler->GetPlayer();
        for (auto const& [id, plot] : sLandPlotMgr->GetPlots())
        {
            std::string status = "for sale";
            if (LandPlots::IsPlotSold(id))
            {
                status = player && LandPlots::HoldsDeed(player, id) ? "yours" : "owned";
                if (LandPlots::IsPlotFrozen(id))
                    status += ", frozen";
            }

            handler->PSendSysMessage("Plot {}: {} - {} - {}", id, plot.name, status, FormatMoney(plot.price));
        }

        return true;
    }

    static bool HandleShow(ChatHandler* handler, uint32 plotId)
    {
        LandPlots::Plot const* plot = sLandPlotMgr->GetPlot(plotId);
        if (!plot || !sLandPlotMgr->IsEnabled())
        {
            handler->SendSysMessage("No such plot. Use .plot list");
            return true;
        }

        LandPlots::ShowQuest(handler->GetPlayer(), *plot);
        return true;
    }

    static bool HandleHide(ChatHandler* handler)
    {
        uint32 const removed = LandPlots::HideQuests(handler->GetPlayer());
        handler->PSendSysMessage("Removed {} land map(s) from your quest log.", removed);
        return true;
    }

    static bool HandleCreate(ChatHandler* handler, Tail name)
    {
        handler->SendSysMessage(sLandPlotMgr->CreateDraft(handler->GetPlayer(), std::string(name)));
        return true;
    }

    static bool HandlePoint(ChatHandler* handler)
    {
        handler->SendSysMessage(sLandPlotMgr->AddDraftPoint(handler->GetPlayer()));
        return true;
    }

    static bool HandleUndo(ChatHandler* handler)
    {
        handler->SendSysMessage(sLandPlotMgr->UndoDraftPoint(handler->GetPlayer()));
        return true;
    }

    static bool HandleCancel(ChatHandler* handler)
    {
        handler->SendSysMessage(sLandPlotMgr->CancelDraft(handler->GetPlayer()->GetGUID()));
        return true;
    }

    static bool HandleSave(ChatHandler* handler)
    {
        handler->SendSysMessage(sLandPlotMgr->SaveDraft(handler->GetPlayer()));
        return true;
    }

    static bool HandleDelete(ChatHandler* handler, uint32 plotId, Optional<EXACT_SEQUENCE("force")> force)
    {
        handler->SendSysMessage(sLandPlotMgr->DeletePlot(plotId, force.has_value()));
        return true;
    }

    // The deed goes to the selected player, or to yourself.
    static bool HandleDeed(ChatHandler* handler, uint32 plotId)
    {
        LandPlots::Plot const* plot = sLandPlotMgr->GetPlot(plotId);
        Player* target = handler->getSelectedPlayerOrSelf();
        if (!plot || !target)
        {
            handler->SendSysMessage("No such plot. Use .plot list");
            return true;
        }

        std::string const result = LandPlots::GrantDeed(target, *plot);
        ChatHandler(target->GetSession()).SendSysMessage(result);
        if (target != handler->GetPlayer())
            handler->PSendSysMessage("{}: {}", target->GetName(), result);

        return true;
    }
};

void AddLandPlotsScripts()
{
    new land_plots_world();
    new land_plots_player();
    new npc_land_registry();
    new npc_land_beacon();
    new go_land_plot_sign();
    new land_plots_commandscript();
}
