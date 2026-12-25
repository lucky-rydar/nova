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
// and the deed, which opens the addon's management window.

#include "AllCreatureScript.h"
#include "AllGameObjectScript.h"
#include "Chat.h"
#include "Config.h"
#include "Creature.h"
#include "GameObject.h"
#include "Item.h"
#include "LandDeed.h"
#include "LandPlotApi.h"
#include "LandPlotMgr.h"
#include "ObjectAccessor.h"
#include "PlaceableObjects.h"
#include "Player.h"
#include "PlayerScript.h"
#include "Spell.h"
#include "SpellMgr.h"
#include "WorldScript.h"
#include <functional>
#include <mutex>

namespace
{
    // Item use is handled while maps update; changes wait for the world thread.
    std::vector<std::function<void()>> deferred;
    std::mutex deferredLock;

    void Defer(std::function<void()> action)
    {
        std::lock_guard<std::mutex> guard(deferredLock);
        deferred.push_back(std::move(action));
    }

    void UseDeed(Player* player, Item* deed)
    {
        if (!sLandPlotMgr->IsEnabled())
            return;

        uint32 const plotId = LandPlots::GetDeedPlotId(deed);
        if (!plotId)
            ChatHandler(player->GetSession()).SendSysMessage("This deed is void.");
        else if (!LandPlots::CanManagePlot(player, plotId))
            ChatHandler(player->GetSession()).SendSysMessage("Only the holder of the deed may do this.");
        else
            LandPlots::OpenDeed(player, plotId);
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
        uint32 const entry = item->GetEntry();
        bool const deed = LandPlots::IsDeedItem(entry);
        if (!deed && !LandPlots::FindPlaceable(entry))
            return true;

        // Without an answer the client keeps the cast pending. The server never casts the spell.
        if (SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(item->GetTemplate()->Spells[0].SpellId))
            Spell::SendCastResult(player, spellInfo, castCount, SPELL_FAILED_DONT_REPORT);

        if (deed)
            UseDeed(player, item);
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

    void OnStartup() override
    {
        LandPlots::LoadPlaceables();
        LandPlots::LoadPlacedObjects();
    }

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

void AddPlaceableScripts()
{
    new placeable_items_player();
    new placeable_items_world();
    new placeable_creatures();
    new placeable_gameobjects();
}
