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

// Spike: items that show the ground circle on right click and place an object there.
// Placed objects live in memory only and are gone after a server restart.

#include "Chat.h"
#include "CommandScript.h"
#include "Creature.h"
#include "CreatureScript.h"
#include "GameObject.h"
#include "GameObjectScript.h"
#include "Item.h"
#include "LandPlotMgr.h"
#include "Map.h"
#include "MapMgr.h"
#include "Player.h"
#include "PlayerScript.h"
#include "ScriptedGossip.h"
#include "Spell.h"
#include "SpellMgr.h"
#include "TemporarySummon.h"
#include <mutex>
#include <unordered_map>

using namespace Acore::ChatCommands;

namespace
{
    enum class PlaceableType
    {
        GameObject,
        Creature
    };

    struct Placeable
    {
        uint32 ItemId;
        PlaceableType Type;
        uint32 Entry;     // gameobject_template or creature_template entry
        char const* Name;
    };

    constexpr Placeable PLACEABLES[] =
    {
        { 4579, PlaceableType::GameObject, 900200, "tent" },
        { 3503, PlaceableType::GameObject, 900201, "house" },
        { 4486, PlaceableType::Creature,   900200, "smith" }
    };

    // The item's on-use spell (Toss Bucket, 3 yard circle, 25 yard range) only makes
    // the client show the targeting circle. The server never casts it.
    constexpr float MAX_PLACE_DISTANCE = 30.0f;
    constexpr float MAX_PICKUP_DISTANCE = 30.0f;

    constexpr uint32 ACTION_PICK_UP = 1;
    constexpr uint32 ACTION_REPAIR = 2;

    struct PlacedObject
    {
        ObjectGuid Owner;
        uint32 ItemId = 0;
        uint32 MapId = 0;
        Position Pos;
        char const* Name = "";
    };

    // Keyed by the spawned object's guid. Maps may update in parallel.
    std::unordered_map<ObjectGuid, PlacedObject> placedObjects;
    std::mutex placedLock;

    Placeable const* FindPlaceable(uint32 itemId)
    {
        for (Placeable const& placeable : PLACEABLES)
            if (placeable.ItemId == itemId)
                return &placeable;

        return nullptr;
    }

    ObjectGuid Spawn(Map* map, Placeable const& placeable, Position const& pos)
    {
        if (placeable.Type == PlaceableType::Creature)
        {
            TempSummon* creature = map->SummonCreature(placeable.Entry, pos);
            return creature ? creature->GetGUID() : ObjectGuid::Empty;
        }

        GameObject* go = map->SummonGameObject(placeable.Entry, pos, 0.0f, 0.0f, 0.0f, 0.0f, 0);
        return go ? go->GetGUID() : ObjectGuid::Empty;
    }

    void Despawn(ObjectGuid guid, uint32 mapId)
    {
        Map* map = sMapMgr->FindMap(mapId, 0);
        if (!map)
            return;

        if (guid.IsGameObject())
        {
            if (GameObject* go = map->GetGameObject(guid))
                go->Delete();
        }
        else if (Creature* creature = map->GetCreature(guid))
            creature->DespawnOrUnsummon();
    }

    // Returns the item to the player and removes the object.
    void PickUp(Player* player, ObjectGuid guid)
    {
        ChatHandler chat(player->GetSession());
        PlacedObject placed;
        {
            std::lock_guard<std::mutex> guard(placedLock);
            auto const itr = placedObjects.find(guid);
            if (itr == placedObjects.end())
                return;

            if (itr->second.Owner != player->GetGUID() && !player->IsGameMaster())
            {
                chat.SendSysMessage("This does not belong to you.");
                return;
            }

            placed = itr->second;
            if (!player->AddItem(placed.ItemId, 1))
            {
                chat.SendSysMessage("Make room in your bags first.");
                return;
            }

            placedObjects.erase(itr);
        }

        Despawn(guid, placed.MapId);
        chat.PSendSysMessage("You picked up the {}. Use the item to place it again.", placed.Name);
    }

    void Place(Player* player, Item* item, Placeable const& placeable, SpellCastTargets const& targets)
    {
        ChatHandler chat(player->GetSession());
        if (!targets.HasDst() || player->GetTransport())
        {
            chat.SendSysMessage("You cannot place this here.");
            return;
        }

        if (player->IsInCombat() || !player->IsAlive())
        {
            chat.SendSysMessage("You cannot place this right now.");
            return;
        }

        Position pos = *targets.GetDstPos();
        if (player->GetExactDist2d(pos) > MAX_PLACE_DISTANCE)
        {
            chat.SendSysMessage("That spot is too far away.");
            return;
        }

        if (!sLandPlotMgr->IsEnabled() ||
            !sLandPlotMgr->FindPlotAt(player->GetMapId(), pos.GetPositionX(), pos.GetPositionY()))
        {
            chat.SendSysMessage("You can only place this inside a land plot.");
            return;
        }

        // The object faces whoever placed it.
        pos.SetOrientation(pos.GetAbsoluteAngle(player->GetPositionX(), player->GetPositionY()));

        ObjectGuid const guid = Spawn(player->GetMap(), placeable, pos);
        if (!guid)
        {
            chat.PSendSysMessage("Could not place the {}.", placeable.Name);
            return;
        }

        {
            std::lock_guard<std::mutex> guard(placedLock);
            placedObjects[guid] = { player->GetGUID(), placeable.ItemId, player->GetMapId(), pos, placeable.Name };
        }

        player->DestroyItem(item->GetBagSlot(), item->GetSlot(), true);
        chat.PSendSysMessage("You placed the {}. Type .placed pickup next to it to take it back.", placeable.Name);
    }
}

class placeable_items_player : public PlayerScript
{
public:
    placeable_items_player() : PlayerScript("placeable_items_player", { PLAYERHOOK_CAN_CAST_ITEM_USE_SPELL }) { }

    // Used instead of ItemScript::OnUse because only this hook gets the cast count.
    bool OnPlayerCanCastItemUseSpell(Player* player, Item* item, SpellCastTargets const& targets, uint8 castCount,
        uint32 /*glyphIndex*/) override
    {
        Placeable const* placeable = FindPlaceable(item->GetEntry());
        if (!placeable)
            return true;

        // Without an answer the client keeps the cast pending.
        if (SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(item->GetTemplate()->Spells[0].SpellId))
            Spell::SendCastResult(player, spellInfo, castCount, SPELL_FAILED_DONT_REPORT);

        Place(player, item, *placeable, targets);
        return false;
    }
};

class go_placeable_object : public GameObjectScript
{
public:
    go_placeable_object() : GameObjectScript("go_placeable_object") { }

    bool OnGossipHello(Player* player, GameObject* go) override
    {
        ClearGossipMenuFor(player);
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Pick it up", GOSSIP_SENDER_MAIN, ACTION_PICK_UP);
        SendGossipMenuFor(player, DEFAULT_GOSSIP_MESSAGE, go->GetGUID());
        return true;
    }

    bool OnGossipSelect(Player* player, GameObject* go, uint32 /*sender*/, uint32 action) override
    {
        CloseGossipMenuFor(player);
        if (action == ACTION_PICK_UP)
            PickUp(player, go->GetGUID());

        return true;
    }
};

class npc_placeable_smith : public CreatureScript
{
public:
    npc_placeable_smith() : CreatureScript("npc_placeable_smith") { }

    bool OnGossipHello(Player* player, Creature* creature) override
    {
        ClearGossipMenuFor(player);
        AddGossipItemFor(player, GOSSIP_ICON_VENDOR, "Repair all my items", GOSSIP_SENDER_MAIN, ACTION_REPAIR);
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Pack up (take back as an item)", GOSSIP_SENDER_MAIN,
            ACTION_PICK_UP);
        SendGossipMenuFor(player, DEFAULT_GOSSIP_MESSAGE, creature->GetGUID());
        return true;
    }

    bool OnGossipSelect(Player* player, Creature* creature, uint32 /*sender*/, uint32 action) override
    {
        CloseGossipMenuFor(player);
        if (action == ACTION_REPAIR)
            player->DurabilityRepairAll(true, 1.0f, false);
        else if (action == ACTION_PICK_UP)
            PickUp(player, creature->GetGUID());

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
        static ChatCommandTable commandTable =
        {
            { "placed", placedTable }
        };
        return commandTable;
    }

    // Takes back the nearest object of yours (in GM mode: of anyone). A house cannot be clicked.
    static bool HandlePickUpCommand(ChatHandler* handler)
    {
        Player* player = handler->GetPlayer();
        ObjectGuid nearest;
        float nearestDistance = MAX_PICKUP_DISTANCE;
        {
            std::lock_guard<std::mutex> guard(placedLock);
            for (auto const& [guid, placed] : placedObjects)
            {
                if (placed.MapId != player->GetMapId())
                    continue;

                if (placed.Owner != player->GetGUID() && !player->IsGameMaster())
                    continue;

                float const distance = player->GetExactDist2d(placed.Pos);
                if (distance > nearestDistance)
                    continue;

                nearest = guid;
                nearestDistance = distance;
            }
        }

        if (!nearest)
        {
            handler->SendSysMessage("There is nothing of yours nearby.");
            return true;
        }

        PickUp(player, nearest);
        return true;
    }
};

void AddPlaceableScripts()
{
    new placeable_items_player();
    new go_placeable_object();
    new npc_placeable_smith();
    new placeable_commandscript();
}
