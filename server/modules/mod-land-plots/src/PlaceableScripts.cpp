/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

// Building: items that show the ground circle on right click and place an object there,
// the deed's management menu and the Builder's Hammer that moves objects.

#include "AllCreatureScript.h"
#include "AllGameObjectScript.h"
#include "Chat.h"
#include "CommandScript.h"
#include "Config.h"
#include "Creature.h"
#include "GameObject.h"
#include "GameObjectScript.h"
#include "Item.h"
#include "LandDeed.h"
#include "LandPlotMgr.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "PlaceableObjects.h"
#include "Player.h"
#include "PlayerScript.h"
#include "ScriptedGossip.h"
#include "Spell.h"
#include "SpellMgr.h"
#include "StringFormat.h"
#include "WorldScript.h"
#include <algorithm>
#include <functional>
#include <mutex>

using namespace Acore::ChatCommands;

namespace
{
    constexpr float MAX_PICKUP_COMMAND_DISTANCE = 30.0f;
    constexpr float ROTATION_STEP = 0.7853982f;     // 45 degrees

    constexpr uint32 MENU_DEED = 900210;            // gossip menu id and npc_text id
    constexpr uint32 SENDER_PAGE = 1;               // action: number of objects to skip
    constexpr uint32 SENDER_OBJECT = 2;             // action: object id, as below
    constexpr uint32 SENDER_MOVE = 3;
    constexpr uint32 SENDER_LEFT = 4;
    constexpr uint32 SENDER_RIGHT = 5;
    constexpr uint32 SENDER_PICK_UP = 6;

    // A gossip menu holds 32 items at most.
    constexpr uint32 OBJECTS_PER_PAGE = 25;

    constexpr uint32 ACTION_PICK_UP = 1;

    // What the player is doing with their deed. Lives on the Player object.
    struct BuildState : DataMap::Base
    {
        uint32 MenuPlotId = 0;
        uint32 MovingObjectId = 0;
    };

    BuildState* GetState(Player* player)
    {
        return player->CustomData.GetDefault<BuildState>("mod-land-plots-build");
    }

    // Item use is handled while maps update; changes wait for the world thread.
    std::vector<std::function<void()>> deferred;
    std::mutex deferredLock;

    void Defer(std::function<void()> action)
    {
        std::lock_guard<std::mutex> guard(deferredLock);
        deferred.push_back(std::move(action));
    }

    void ShowObjectList(Player* player, uint32 skip)
    {
        uint32 const plotId = GetState(player)->MenuPlotId;
        std::vector<LandPlots::PlacedObject const*> objects = LandPlots::GetPlotObjects(plotId);
        if (objects.empty())
        {
            ChatHandler(player->GetSession()).SendSysMessage("Nothing is built on this plot yet.");
            CloseGossipMenuFor(player);
            return;
        }

        // Nearest first, objects on other maps last.
        auto const distance = [player](LandPlots::PlacedObject const* object)
        {
            return object->mapId == player->GetMapId() ? player->GetExactDist2d(&object->pos) : 1e9f;
        };
        std::stable_sort(objects.begin(), objects.end(),
            [&distance](auto const* a, auto const* b) { return distance(a) < distance(b); });

        ClearGossipMenuFor(player);
        player->PlayerTalkClass->GetGossipMenu().SetMenuId(MENU_DEED);
        for (std::size_t i = skip; i < objects.size() && i < skip + OBJECTS_PER_PAGE; ++i)
        {
            float const yards = distance(objects[i]);
            std::string label = objects[i]->placeable->name;
            if (yards < 1e9f)
                label += Acore::StringFormat(" ({:.0f} yd)", yards);

            AddGossipItemFor(player, GOSSIP_ICON_CHAT, label, SENDER_OBJECT, objects[i]->id);
        }

        if (objects.size() > skip + OBJECTS_PER_PAGE)
            AddGossipItemFor(player, GOSSIP_ICON_CHAT, "More", SENDER_PAGE, skip + OBJECTS_PER_PAGE);

        if (skip)
            AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Back to the first page", SENDER_PAGE, 0);

        SendGossipMenuFor(player, MENU_DEED, player->GetGUID());
    }

    void ShowObjectMenu(Player* player, uint32 objectId)
    {
        LandPlots::PlacedObject const* object = LandPlots::GetPlacedObject(objectId);
        if (!object || object->plotId != GetState(player)->MenuPlotId)
        {
            ShowObjectList(player, 0);
            return;
        }

        std::string const name = object->placeable->name;
        ClearGossipMenuFor(player);
        player->PlayerTalkClass->GetGossipMenu().SetMenuId(MENU_DEED);
        AddGossipItemFor(player, GOSSIP_ICON_INTERACT_1, "Move the " + name, SENDER_MOVE, objectId);
        AddGossipItemFor(player, GOSSIP_ICON_INTERACT_1, "Rotate left", SENDER_LEFT, objectId);
        AddGossipItemFor(player, GOSSIP_ICON_INTERACT_1, "Rotate right", SENDER_RIGHT, objectId);
        AddGossipItemFor(player, GOSSIP_ICON_VENDOR, "Pick up", SENDER_PICK_UP, objectId);
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Back to the list", SENDER_PAGE, 0);
        SendGossipMenuFor(player, MENU_DEED, player->GetGUID());
    }

    void OpenDeedMenu(Player* player, Item* deed)
    {
        uint32 const plotId = LandPlots::GetDeedPlotId(deed);
        if (!plotId)
        {
            ChatHandler(player->GetSession()).SendSysMessage("This deed is void.");
            return;
        }

        if (!LandPlots::CanManagePlot(player, plotId))
            return;

        GetState(player)->MenuPlotId = plotId;
        ShowObjectList(player, 0);
    }

    void UseHammer(Player* player, SpellCastTargets const& targets)
    {
        BuildState* state = GetState(player);
        if (!state->MovingObjectId || !targets.HasDst())
        {
            ChatHandler(player->GetSession()).SendSysMessage(
                "Right click your deed, choose an object and Move, then use the hammer.");
            return;
        }

        Defer([playerGuid = player->GetGUID(), objectId = state->MovingObjectId, pos = Position(*targets.GetDstPos())]
        {
            if (Player* mover = ObjectAccessor::FindPlayer(playerGuid))
                LandPlots::MoveObject(mover, objectId, pos);
        });
    }
}

class placeable_items_player : public PlayerScript
{
public:
    placeable_items_player() : PlayerScript("placeable_items_player",
        { PLAYERHOOK_CAN_CAST_ITEM_USE_SPELL, PLAYERHOOK_ON_GOSSIP_SELECT }) { }

    // Used instead of ItemScript::OnUse because only this hook gets the cast count.
    bool OnPlayerCanCastItemUseSpell(Player* player, Item* item, SpellCastTargets const& targets, uint8 castCount,
        uint32 /*glyphIndex*/) override
    {
        uint32 const entry = item->GetEntry();
        bool const deed = LandPlots::IsDeedItem(entry);
        bool const hammer = entry == LandPlots::BUILDER_HAMMER_ITEM;
        if (!deed && !hammer && !LandPlots::FindPlaceable(entry))
            return true;

        // Without an answer the client keeps the cast pending. The server never casts the spell.
        if (SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(item->GetTemplate()->Spells[0].SpellId))
            Spell::SendCastResult(player, spellInfo, castCount, SPELL_FAILED_DONT_REPORT);

        if (deed)
            OpenDeedMenu(player, item);
        else if (hammer)
            UseHammer(player, targets);
        else if (targets.HasDst())
        {
            Defer([playerGuid = player->GetGUID(), itemGuid = item->GetGUID(), pos = Position(*targets.GetDstPos())]
            {
                if (Player* builder = ObjectAccessor::FindPlayer(playerGuid))
                    if (Item* used = builder->GetItemByGuid(itemGuid))
                        LandPlots::PlaceObject(builder, used, pos);
            });
        }

        return false;
    }

    void OnPlayerGossipSelect(Player* player, uint32 menuId, uint32 sender, uint32 action) override
    {
        if (menuId != MENU_DEED)
            return;

        BuildState* state = GetState(player);
        if (!LandPlots::CanManagePlot(player, state->MenuPlotId))
        {
            CloseGossipMenuFor(player);
            return;
        }

        if (sender == SENDER_PAGE)
        {
            ShowObjectList(player, action);
            return;
        }

        LandPlots::PlacedObject const* object = LandPlots::GetPlacedObject(action);
        if (sender == SENDER_OBJECT || !object || object->plotId != state->MenuPlotId)
        {
            ShowObjectMenu(player, action);
            return;
        }

        if (sender == SENDER_MOVE)
        {
            state->MovingObjectId = action;
            CloseGossipMenuFor(player);
            ChatHandler(player->GetSession()).PSendSysMessage(
                "Use your Builder's Hammer and click where the {} should stand.", object->placeable->name);
        }
        else if (sender == SENDER_LEFT || sender == SENDER_RIGHT)
        {
            // Orientation grows counterclockwise, seen from above.
            LandPlots::RotateObject(player, action, sender == SENDER_LEFT ? ROTATION_STEP : -ROTATION_STEP);
            ShowObjectMenu(player, action);
        }
        else if (sender == SENDER_PICK_UP)
        {
            LandPlots::PickUpObject(player, action);
            ShowObjectList(player, 0);
        }
    }
};

class placeable_items_world : public WorldScript
{
public:
    placeable_items_world() : WorldScript("placeable_items_world",
        { WORLDHOOK_ON_AFTER_CONFIG_LOAD, WORLDHOOK_ON_STARTUP, WORLDHOOK_ON_UPDATE }) { }

    void OnAfterConfigLoad(bool /*reload*/) override
    {
        LandPlots::SetObjectLimit(sConfigMgr->GetOption<uint32>("LandPlots.ObjectLimit", 50));
    }

    void OnStartup() override { LandPlots::LoadPlacedObjects(); }

    // Runs after all maps have updated.
    void OnUpdate(uint32 /*diff*/) override
    {
        std::vector<std::function<void()>> actions;
        {
            std::lock_guard<std::mutex> guard(deferredLock);
            actions.swap(deferred);
        }

        for (std::function<void()> const& action : actions)
            action();
    }
};

class placeable_creatures : public AllCreatureScript
{
public:
    placeable_creatures() : AllCreatureScript("placeable_creatures") { }

    void OnCreatureAddWorld(Creature* creature) override { LandPlots::OnPlacedSpawned(creature); }
    void OnCreatureRemoveWorld(Creature* creature) override { LandPlots::OnPlacedRemoved(creature->GetGUID()); }
};

class placeable_gameobjects : public AllGameObjectScript
{
public:
    placeable_gameobjects() : AllGameObjectScript("placeable_gameobjects") { }

    void OnGameObjectAddWorld(GameObject* go) override { LandPlots::OnPlacedSpawned(go); }
    void OnGameObjectRemoveWorld(GameObject* go) override { LandPlots::OnPlacedRemoved(go->GetGUID()); }
};

class go_placeable_object : public GameObjectScript
{
public:
    go_placeable_object() : GameObjectScript("go_placeable_object") { }

    bool OnGossipHello(Player* player, GameObject* go) override
    {
        uint32 const plotId = LandPlots::GetPlacedPlotId(go->GetGUID());
        if (!plotId || !LandPlots::CanManagePlot(player, plotId))
            return true;

        ClearGossipMenuFor(player);
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Pick it up", GOSSIP_SENDER_MAIN, ACTION_PICK_UP);
        SendGossipMenuFor(player, DEFAULT_GOSSIP_MESSAGE, go->GetGUID());
        return true;
    }

    bool OnGossipSelect(Player* player, GameObject* go, uint32 /*sender*/, uint32 action) override
    {
        CloseGossipMenuFor(player);
        if (action == ACTION_PICK_UP)
            LandPlots::PickUpPlaced(player, go->GetGUID());

        return true;
    }
};

class placeable_commandscript : public CommandScript
{
public:
    placeable_commandscript() : CommandScript("placeable_commandscript") { }

    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable placedTable =
        {
            { "pickup", HandlePickUpCommand, SEC_PLAYER, Console::No }
        };
        // Merged with the "plot" commands of the plot editor.
        static ChatCommandTable plotTable =
        {
            { "items", HandleItemsCommand, SEC_GAMEMASTER, Console::Yes }
        };
        static ChatCommandTable commandTable =
        {
            { "placed", placedTable },
            { "plot", plotTable }
        };
        return commandTable;
    }

    // Takes back the nearest object of your plot. A house cannot be clicked.
    static bool HandlePickUpCommand(ChatHandler* handler)
    {
        Player* player = handler->GetPlayer();
        if (uint32 const objectId = LandPlots::FindNearestManaged(player, MAX_PICKUP_COMMAND_DISTANCE))
            LandPlots::PickUpObject(player, objectId);
        else
            handler->SendSysMessage("There is nothing of yours nearby.");

        return true;
    }

    static bool HandleItemsCommand(ChatHandler* handler)
    {
        for (LandPlots::Placeable const& placeable : LandPlots::GetPlaceables())
            handler->PSendSysMessage(".additem {} - {}", placeable.itemId, placeable.name);

        handler->PSendSysMessage(".additem {} - Builder's Hammer", LandPlots::BUILDER_HAMMER_ITEM);
        return true;
    }
};

void AddPlaceableScripts()
{
    new placeable_items_player();
    new placeable_items_world();
    new placeable_creatures();
    new placeable_gameobjects();
    new go_placeable_object();
    new placeable_commandscript();
}
