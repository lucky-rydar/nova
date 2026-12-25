#include "Chat.h"
#include "CommandScript.h"
#include "Creature.h"
#include "CreatureScript.h"
#include "GameObject.h"
#include "GameObjectScript.h"
#include "LandDeed.h"
#include "LandPlotApi.h"
#include "LandPlotMgr.h"
#include "Map.h"
#include "PassiveAI.h"
#include "Player.h"
#include "PlayerScript.h"
#include "ScriptedGossip.h"
#include "StringFormat.h"
#include "WorldScript.h"

using namespace Acore::ChatCommands;

namespace
{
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
        CloseGossipMenuFor(player);
        if (sLandPlotMgr->IsEnabled())
            LandPlots::OpenRegistry(player, creature);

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
        LandPlots::Plot const* plot = sLandPlotMgr->GetPlotBySign(go->GetSpawnId());
        if (plot && sLandPlotMgr->IsEnabled())
            LandPlots::OpenSign(player, plot->id);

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
            { "delete", HandleDelete, SEC_GAMEMASTER, Console::Yes },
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

    static bool HandleDelete(ChatHandler* handler, uint32 plotId, Optional<EXACT_SEQUENCE("force")> force)
    {
        LandPlots::PlotDelete const result = sLandPlotMgr->DeletePlot(plotId, force.has_value());
        handler->SendSysMessage(result.message);
        if (result.needForce)
            handler->PSendSysMessage("Use .plot delete {} force to delete it anyway.", plotId);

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
