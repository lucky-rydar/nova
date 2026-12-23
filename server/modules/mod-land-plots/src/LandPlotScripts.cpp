#include "Chat.h"
#include "CommandScript.h"
#include "CreatureScript.h"
#include "GameObjectScript.h"
#include "LandPlotMgr.h"
#include "ObjectMgr.h"
#include "Player.h"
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

            // Prototype only: check how the client draws several areas in one quest.
            AddGossipItemFor(player, GOSSIP_ICON_INTERACT_1, "Test: two areas, same objective", SENDER_SHOW, 30002);
            AddGossipItemFor(player, GOSSIP_ICON_INTERACT_1, "Test: two areas, two objectives", SENDER_SHOW, 30003);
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
    new npc_land_registry();
    new go_land_plot_sign();
    new land_plots_commandscript();
}
