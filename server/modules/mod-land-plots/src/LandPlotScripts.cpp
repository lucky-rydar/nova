#include "Chat.h"
#include "CommandScript.h"
#include "Creature.h"
#include "CreatureScript.h"
#include "GameObjectScript.h"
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

    constexpr uint32 SENDER_SHOW = 1;
    constexpr uint32 SENDER_HIDE = 2;

    // gameobject_template.entry of a plot sign is SIGN_ENTRY_BASE + plot id.
    constexpr uint32 SIGN_ENTRY_BASE = 900100;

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
    land_plots_player() : PlayerScript("land_plots_player", { PLAYERHOOK_ON_UPDATE }) { }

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
        ClearGossipMenuFor(player);
        if (sLandPlotMgr->IsEnabled())
        {
            for (auto const& [id, plot] : sLandPlotMgr->GetPlots())
                AddGossipItemFor(player, GOSSIP_ICON_CHAT,
                    Acore::StringFormat("Show {} on my map ({})", plot.name, FormatMoney(plot.price)),
                    SENDER_SHOW, plot.questId);
            AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Remove all land maps from my quest log", SENDER_HIDE, 0);
        }

        SendGossipMenuFor(player, NPC_TEXT_REGISTRY, creature);
        return true;
    }

    bool OnGossipSelect(Player* player, Creature* /*creature*/, uint32 sender, uint32 action) override
    {
        CloseGossipMenuFor(player);
        if (!sLandPlotMgr->IsEnabled())
            return true;

        if (sender == SENDER_SHOW)
            LandPlots::ShowQuest(player, action);
        else if (sender == SENDER_HIDE)
            LandPlots::HideQuests(player);

        return true;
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
        LandPlots::Plot const* plot = sLandPlotMgr->GetPlot(go->GetEntry() - SIGN_ENTRY_BASE);
        if (!plot || !sLandPlotMgr->IsEnabled())
            return true;

        ClearGossipMenuFor(player);
        ChatHandler chat(player->GetSession());
        chat.PSendSysMessage("{}: not owned yet, price {}.", plot->name, FormatMoney(plot->price));
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Show this plot on my map", SENDER_SHOW, plot->questId);
        SendGossipMenuFor(player, NPC_TEXT_SIGN, go->GetGUID());
        return true;
    }

    bool OnGossipSelect(Player* player, GameObject* /*go*/, uint32 sender, uint32 action) override
    {
        CloseGossipMenuFor(player);
        if (sender == SENDER_SHOW && sLandPlotMgr->IsEnabled())
            LandPlots::ShowQuest(player, action);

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
            { "where", HandleWhere, SEC_PLAYER, Console::No },
            { "list",  HandleList,  SEC_PLAYER, Console::Yes },
            { "show",  HandleShow,  SEC_PLAYER, Console::No },
            { "hide",  HandleHide,  SEC_PLAYER, Console::No },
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
        for (auto const& [id, plot] : sLandPlotMgr->GetPlots())
            handler->PSendSysMessage("Plot {}: {} - {}", id, plot.name, FormatMoney(plot.price));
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

        LandPlots::ShowQuest(handler->GetPlayer(), plot->questId);
        return true;
    }

    static bool HandleHide(ChatHandler* handler)
    {
        uint32 const removed = LandPlots::HideQuests(handler->GetPlayer());
        handler->PSendSysMessage("Removed {} land map(s) from your quest log.", removed);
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
