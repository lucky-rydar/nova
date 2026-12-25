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

// Service NPCs that can be placed on a land plot. Anyone may use them.

#include "Chat.h"
#include "Creature.h"
#include "CreatureScript.h"
#include "LandBuild.h"
#include "LandDeed.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "ScriptedGossip.h"

namespace
{
    constexpr uint32 ACTION_PICK_UP = 1;
    constexpr uint32 ACTION_SERVICE = 2;

    // Sayge's Dark Fortune of Damage from the Darkmoon Faire: +10% damage for 2 hours, no level requirement.
    constexpr uint32 SPELL_INNKEEPER_BUFF = 23768;

    class PlaceableServiceNpc : public CreatureScript
    {
    public:
        PlaceableServiceNpc(char const* scriptName, GossipOptionIcon icon, char const* option) :
            CreatureScript(scriptName), _icon(icon), _option(option) { }

        bool OnGossipHello(Player* player, Creature* creature) override
        {
            ClearGossipMenuFor(player);

            // 0 = not a placed object (e.g. spawned with .npc add).
            uint32 const plotId = LandPlots::GetPlacedPlotId(creature->GetGUID());
            if (IsRefused(player, plotId))
            {
                CloseGossipMenuFor(player);
                return true;
            }

            AddGossipItemFor(player, _icon, _option, GOSSIP_SENDER_MAIN, ACTION_SERVICE);
            if (plotId && (player->IsGameMaster() || LandPlots::HoldsDeed(player, plotId)))
                AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Pack up (take back as an item)", GOSSIP_SENDER_MAIN,
                    ACTION_PICK_UP);

            SendGossipMenuFor(player, DEFAULT_GOSSIP_MESSAGE, creature->GetGUID());
            return true;
        }

        bool OnGossipSelect(Player* player, Creature* creature, uint32 /*sender*/, uint32 action) override
        {
            CloseGossipMenuFor(player);

            // The deed may have moved while the menu was open.
            uint32 const plotId = LandPlots::GetPlacedPlotId(creature->GetGUID());
            if (IsRefused(player, plotId))
                return true;

            if (action == ACTION_SERVICE)
                Serve(player);
            else if (action == ACTION_PICK_UP && plotId &&
                (player->IsGameMaster() || LandPlots::HoldsDeed(player, plotId)))
                LandPlots::PickUpPlaced(player, creature->GetGUID());

            return true;
        }

    protected:
        virtual void Serve(Player* player) = 0;

    private:
        static bool IsRefused(Player* player, uint32 plotId)
        {
            if (!plotId || !LandPlots::IsPlotFrozen(plotId))
                return false;

            ChatHandler(player->GetSession()).SendSysMessage("Nobody holds the deed of this land. No service for now.");
            return true;
        }

        GossipOptionIcon _icon;
        char const* _option;
    };
}

class npc_placeable_smith : public PlaceableServiceNpc
{
public:
    npc_placeable_smith() : PlaceableServiceNpc("npc_placeable_smith", GOSSIP_ICON_VENDOR, "Repair all my items") { }

protected:
    void Serve(Player* player) override
    {
        player->DurabilityRepairAll(true, 1.0f, false);
    }
};

class npc_placeable_innkeeper : public PlaceableServiceNpc
{
public:
    npc_placeable_innkeeper() :
        PlaceableServiceNpc("npc_placeable_innkeeper", GOSSIP_ICON_CHAT, "Pour me something strong") { }

protected:
    void Serve(Player* player) override
    {
        player->CastSpell(player, SPELL_INNKEEPER_BUFF, true);
    }
};

class npc_placeable_porter : public PlaceableServiceNpc
{
public:
    npc_placeable_porter() :
        PlaceableServiceNpc("npc_placeable_porter", GOSSIP_ICON_TAXI, "Send me to my capital") { }

protected:
    void Serve(Player* player) override
    {
        ChatHandler chat(player->GetSession());
        if (player->IsInCombat())
        {
            chat.SendSysMessage("You cannot travel while in combat.");
            return;
        }

        GameTele const* tele = sObjectMgr->GetGameTele(
            player->GetTeamId() == TEAM_ALLIANCE ? "Stormwind" : "Orgrimmar", true);
        if (!tele)
        {
            chat.SendSysMessage("The way to your capital is closed.");
            return;
        }

        player->TeleportTo(tele->mapId, tele->position_x, tele->position_y, tele->position_z, tele->orientation);
    }
};

void AddServiceNpcScripts()
{
    new npc_placeable_smith();
    new npc_placeable_innkeeper();
    new npc_placeable_porter();
}
