#include "PlaceableObjects.h"
#include "Chat.h"
#include "Creature.h"
#include "DatabaseEnv.h"
#include "GameObject.h"
#include "GridDefines.h"
#include "Item.h"
#include "LandDeed.h"
#include "LandPlotMgr.h"
#include "Log.h"
#include "Map.h"
#include "MapMgr.h"
#include "ObjectMgr.h"
#include "PlaceableGeometry.h"
#include "Player.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <unordered_map>

namespace LandPlots
{
    namespace
    {
        // Read once at startup, before anything can use it.
        std::vector<Placeable> placeables;

        // The ground circle reaches 25 yards, plus some slack.
        constexpr float MAX_PLACE_DISTANCE = 35.0f;

        uint32 objectLimit = 50;
        uint32 nextId = 1;
        std::map<uint32, PlacedObject> objects;
        // Spawn id to object id. Creature and gameobject spawn ids are separate.
        std::unordered_map<ObjectGuid::LowType, uint32> creatureSpawns;
        std::unordered_map<ObjectGuid::LowType, uint32> gameObjectSpawns;

        // Spawned guid to spawn id. Written while maps update, which may run in parallel.
        std::unordered_map<ObjectGuid, ObjectGuid::LowType> spawnedGuids;
        std::mutex spawnedLock;

        void Tell(Player* player, std::string const& text)
        {
            ChatHandler(player->GetSession()).SendSysMessage(text);
        }

        bool Spawn(PlacedObject& object)
        {
            Placeable const& placeable = *object.placeable;
            Position const& pos = object.pos;
            float const o = pos.GetOrientation();
            object.spawnId = placeable.creature
                ? sObjectMgr->AddCreData(placeable.entry, object.mapId, pos.GetPositionX(), pos.GetPositionY(),
                    pos.GetPositionZ(), o)
                : sObjectMgr->AddGOData(placeable.entry, object.mapId, pos.GetPositionX(), pos.GetPositionY(),
                    pos.GetPositionZ(), o, 0, 0.0f, 0.0f, std::sin(o / 2), std::cos(o / 2));
            if (!object.spawnId)
            {
                LOG_ERROR("module", "mod-land-plots: could not spawn the {}. Is the module's world SQL applied?",
                    placeable.name);
                return false;
            }

            (placeable.creature ? creatureSpawns : gameObjectSpawns)[object.spawnId] = object.id;
            return true;
        }

        // Removing from the world is immediate, deletion follows at the next map update.
        void Despawn(PlacedObject& object)
        {
            if (!object.spawnId)
                return;

            Map* map = sMapMgr->CreateBaseMap(object.mapId);
            if (object.placeable->creature)
            {
                std::vector<Creature*> loaded;
                if (map)
                {
                    auto const bounds = map->GetCreatureBySpawnIdStore().equal_range(object.spawnId);
                    for (auto itr = bounds.first; itr != bounds.second; ++itr)
                        loaded.push_back(itr->second);
                }

                for (Creature* creature : loaded)
                    creature->AddObjectToRemoveList();

                sObjectMgr->DeleteCreatureData(object.spawnId);
                creatureSpawns.erase(object.spawnId);
            }
            else
            {
                std::vector<GameObject*> loaded;
                if (map)
                {
                    auto const bounds = map->GetGameObjectBySpawnIdStore().equal_range(object.spawnId);
                    for (auto itr = bounds.first; itr != bounds.second; ++itr)
                        loaded.push_back(itr->second);
                }

                for (GameObject* go : loaded)
                    go->AddObjectToRemoveList();

                sObjectMgr->DeleteGOData(object.spawnId);
                gameObjectSpawns.erase(object.spawnId);
            }

            object.spawnId = 0;
        }

        struct Step
        {
            float yards;
            float radians;
        };

        // Small, medium and large: 5, 15 and 45 degrees.
        constexpr Step STEPS[OBJECT_STEPS] = { { 0.25f, 0.0872665f }, { 1.0f, 0.2617994f }, { 4.0f, 0.7853982f } };

        // The reason the object cannot stand there, or an empty string. plotId receives the plot.
        std::string CheckSpot(Player* player, Placeable const& placeable, Position const& pos, uint32& plotId)
        {
            if (player->IsInCombat() || !player->IsAlive())
                return "You cannot do this right now.";

            if (player->GetTransport() || player->GetMap()->Instanceable() ||
                !Acore::IsValidMapCoord(pos.GetPositionX(), pos.GetPositionY(), pos.GetPositionZ()))
                return "You cannot place this here.";

            if (!player->IsGameMaster() && player->GetExactDist(&pos) > MAX_PLACE_DISTANCE)
                return "That spot is too far away.";

            Plot const* plot = sLandPlotMgr->IsEnabled()
                ? sLandPlotMgr->FindPlotAt(player->GetMapId(), pos.GetPositionX(), pos.GetPositionY()) : nullptr;
            if (!plot)
                return "You can only place this inside a land plot.";

            if (!CanManagePlot(player, plot->id))
                return "Only the holder of the deed may build on this plot.";

            if (!player->IsGameMaster() && !ContainsCircle(plot->corners, { pos.GetPositionX(), pos.GetPositionY() }, placeable.radius))
                return "Too close to the boundary: the whole object must be inside the plot.";

            plotId = plot->id;
            return "";
        }

        // False if the object could not be spawned there; it then stays where it was.
        bool Respawn(PlacedObject& object, uint32 mapId, Position const& pos)
        {
            uint32 const oldMapId = object.mapId;
            Position const oldPos = object.pos;
            Despawn(object);
            object.mapId = mapId;
            object.pos = pos;
            if (!Spawn(object))
            {
                object.mapId = oldMapId;
                object.pos = oldPos;
                Spawn(object);
                return false;
            }

            CharacterDatabase.Execute("UPDATE `mod_land_object` SET `map` = {}, `x` = {}, `y` = {}, `z` = {}, "
                "`o` = {} WHERE `id` = {}", object.mapId, pos.GetPositionX(), pos.GetPositionY(), pos.GetPositionZ(),
                pos.GetOrientation(), object.id);
            return true;
        }

        std::string MoveObject(Player* player, PlacedObject& object, ObjectAction action, Step const& step)
        {
            float ahead = 0.0f;
            float left = 0.0f;
            float up = 0.0f;
            Position pos = object.pos;
            Point from = { pos.GetPositionX(), pos.GetPositionY() };
            switch (action)
            {
                case ObjectAction::Forward:
                    ahead = step.yards;
                    break;
                case ObjectAction::Back:
                    ahead = -step.yards;
                    break;
                case ObjectAction::Left:
                    left = step.yards;
                    break;
                case ObjectAction::Right:
                    left = -step.yards;
                    break;
                case ObjectAction::Up:
                    up = step.yards;
                    break;
                case ObjectAction::Down:
                    up = -step.yards;
                    break;
                default:    // bring it here
                    from = { player->GetPositionX(), player->GetPositionY() };
                    ahead = object.placeable->radius + 1.0f;
                    pos.m_positionZ = player->GetPositionZ();
                    break;
            }

            Point const to = Offset(from, player->GetOrientation(), ahead, left);
            pos.m_positionX = float(to.x);
            pos.m_positionY = float(to.y);
            pos.m_positionZ += up;
            if (object.placeable->creature)
            {
                // Follow slopes and floors.
                float const floor = player->GetMap()->GetHeight(player->GetPhaseMask(), pos.GetPositionX(),
                    pos.GetPositionY(), pos.GetPositionZ() + 3.0f);
                if (floor > INVALID_HEIGHT)
                    pos.m_positionZ = floor;
            }

            uint32 plotId = 0;
            std::string const refusal = CheckSpot(player, *object.placeable, pos, plotId);
            if (!refusal.empty())
                return refusal;

            if (plotId != object.plotId)
                return "It belongs to another plot.";

            pos.SetOrientation(object.pos.GetOrientation());
            return Respawn(object, player->GetMapId(), pos) ? "" : "It cannot be moved there.";
        }
    }

    void LoadPlaceables()
    {
        QueryResult result = WorldDatabase.Query(
            "SELECT `item_id`, `creature`, `entry`, `radius`, `name` FROM `mod_land_placeable` ORDER BY `entry`");
        if (!result)
        {
            LOG_ERROR("module", "mod-land-plots: nothing to build. Is the module's world SQL applied?");
            return;
        }

        do
        {
            Field* fields = result->Fetch();
            placeables.push_back({ fields[0].Get<uint32>(), fields[1].Get<bool>(), fields[2].Get<uint32>(),
                fields[3].Get<float>(), fields[4].Get<std::string>() });
        } while (result->NextRow());
    }

    std::span<Placeable const> GetPlaceables()
    {
        return placeables;
    }

    Placeable const* FindPlaceable(uint32 itemId)
    {
        for (Placeable const& placeable : placeables)
            if (placeable.itemId == itemId)
                return &placeable;

        return nullptr;
    }

    void SetObjectLimit(uint32 limit)
    {
        objectLimit = limit;
    }

    void LoadPlacedObjects()
    {
        QueryResult result = CharacterDatabase.Query(
            "SELECT `id`, `plot_id`, `item_id`, `map`, `x`, `y`, `z`, `o` FROM `mod_land_object`");
        if (!result)
            return;

        do
        {
            Field* fields = result->Fetch();
            PlacedObject object;
            object.id = fields[0].Get<uint32>();
            object.plotId = fields[1].Get<uint32>();
            object.placeable = FindPlaceable(fields[2].Get<uint32>());
            object.mapId = fields[3].Get<uint16>();
            object.pos.Relocate(fields[4].Get<float>(), fields[5].Get<float>(), fields[6].Get<float>(),
                fields[7].Get<float>());
            nextId = std::max(nextId, object.id + 1);
            if (!object.placeable)
            {
                LOG_ERROR("module", "mod-land-plots: placed object {} has an unknown item, skipped.", object.id);
                continue;
            }

            // Kept even if the spawn fails, so the owner can still pick it up.
            Spawn(objects[object.id] = object);
        } while (result->NextRow());

        LOG_INFO("module", "mod-land-plots: loaded {} placed objects.", objects.size());
    }

    PlacedObject const* GetPlacedObject(uint32 objectId)
    {
        auto const itr = objects.find(objectId);
        return itr == objects.end() ? nullptr : &itr->second;
    }

    std::vector<PlacedObject const*> GetPlotObjects(uint32 plotId)
    {
        std::vector<PlacedObject const*> result;
        for (auto const& [id, object] : objects)
            if (object.plotId == plotId)
                result.push_back(&object);

        return result;
    }

    bool CanManagePlot(Player* player, uint32 plotId)
    {
        return player->IsGameMaster() || HoldsDeed(player, plotId);
    }

    void PlaceObject(Player* player, Item* item, Position pos)
    {
        Placeable const* placeable = FindPlaceable(item->GetEntry());
        if (!placeable || item->IsInTrade() || player->IsBankPos(item->GetPos()))
            return;

        uint32 plotId = 0;
        std::string const refusal = CheckSpot(player, *placeable, pos, plotId);
        if (!refusal.empty())
        {
            Tell(player, refusal);
            return;
        }

        if (!player->IsGameMaster() && CountPlotObjects(plotId) >= objectLimit)
        {
            Tell(player, "This plot cannot hold more objects.");
            return;
        }

        // The object faces whoever placed it.
        pos.SetOrientation(pos.GetAbsoluteAngle(player->GetPositionX(), player->GetPositionY()));

        PlacedObject object;
        object.id = nextId;
        object.plotId = plotId;
        object.mapId = player->GetMapId();
        object.placeable = placeable;
        object.pos = pos;
        if (!Spawn(object))
        {
            Tell(player, Acore::StringFormat("Could not place the {}.", placeable->name));
            return;
        }

        ++nextId;
        objects[object.id] = object;

        // The item leaves the bags and the object is recorded in one transaction.
        player->DestroyItem(item->GetBagSlot(), item->GetSlot(), true);
        CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
        player->SaveInventoryAndGoldToDB(trans);
        trans->Append("INSERT INTO `mod_land_object` (`id`, `plot_id`, `item_id`, `map`, `x`, `y`, `z`, `o`) "
            "VALUES ({}, {}, {}, {}, {}, {}, {}, {})", object.id, object.plotId, placeable->itemId, object.mapId,
            pos.GetPositionX(), pos.GetPositionY(), pos.GetPositionZ(), pos.GetOrientation());
        CharacterDatabase.CommitTransaction(trans);

        Tell(player, Acore::StringFormat("You placed the {}. Right click your deed to manage it.", placeable->name));
    }

    std::string ActOnObject(Player* player, uint32 objectId, ObjectAction action, uint32 step)
    {
        if (action == ObjectAction::PickUp)
            return PickUpObject(player, objectId);

        auto const itr = objects.find(objectId);
        if (itr == objects.end())
            return "It is not there anymore.";

        PlacedObject& object = itr->second;
        if (!CanManagePlot(player, object.plotId))
            return "Only the holder of the deed may do this.";

        if (step >= OBJECT_STEPS)
            return "Unknown step size.";

        if (action == ObjectAction::TurnLeft || action == ObjectAction::TurnRight)
        {
            // Orientation grows counterclockwise, seen from above.
            float const angle = action == ObjectAction::TurnLeft ? STEPS[step].radians : -STEPS[step].radians;
            Position pos = object.pos;
            pos.SetOrientation(WrapAngle(pos.GetOrientation() + angle));
            return Respawn(object, object.mapId, pos) ? "" : "It cannot be turned.";
        }

        // The client always draws an NPC standing on the floor, so it has no height to change.
        if (object.placeable->creature && (action == ObjectAction::Up || action == ObjectAction::Down))
            return "An NPC cannot be raised or lowered.";

        return MoveObject(player, object, action, STEPS[step]);
    }

    std::string PickUpObject(Player* player, uint32 objectId)
    {
        auto const itr = objects.find(objectId);
        if (itr == objects.end())
            return "It is not there anymore.";

        PlacedObject& object = itr->second;
        if (!CanManagePlot(player, object.plotId))
            return "Only the holder of the deed may do this.";

        Placeable const& placeable = *object.placeable;
        ItemPosCountVec dest;
        if (player->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, placeable.itemId, 1) != EQUIP_ERR_OK)
            return "Make room in your bags first.";

        Item* item = player->StoreNewItem(dest, placeable.itemId, true);
        if (!item)
            return "The item could not be created.";

        player->SendNewItem(item, 1, true, false);
        Despawn(object);

        // The item enters the bags and the record goes away in one transaction.
        CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
        player->SaveInventoryAndGoldToDB(trans);
        trans->Append("DELETE FROM `mod_land_object` WHERE `id` = {}", objectId);
        CharacterDatabase.CommitTransaction(trans);
        objects.erase(itr);

        Tell(player, Acore::StringFormat("You picked up the {}.", placeable.name));
        return "";
    }

    uint32 CountPlotObjects(uint32 plotId)
    {
        return uint32(std::count_if(objects.begin(), objects.end(),
            [plotId](auto const& pair) { return pair.second.plotId == plotId; }));
    }

    void RemovePlotObjects(uint32 plotId)
    {
        for (auto itr = objects.begin(); itr != objects.end();)
        {
            if (itr->second.plotId != plotId)
            {
                ++itr;
                continue;
            }

            Despawn(itr->second);
            itr = objects.erase(itr);
        }

        CharacterDatabase.Execute("DELETE FROM `mod_land_object` WHERE `plot_id` = {}", plotId);
    }

    namespace
    {
        // Matched by entry: a new spawn is created before Spawn learns its spawn id.
        bool Register(bool isCreature, uint32 entry, ObjectGuid guid, ObjectGuid::LowType spawnId)
        {
            bool const ours = std::any_of(placeables.begin(), placeables.end(),
                [=](Placeable const& p) { return p.creature == isCreature && p.entry == entry; });
            if (!ours || !spawnId)
                return false;

            std::lock_guard<std::mutex> guard(spawnedLock);
            spawnedGuids[guid] = spawnId;
            return true;
        }

        // The object id behind a spawned guid, or 0.
        uint32 FindObjectId(ObjectGuid guid)
        {
            ObjectGuid::LowType spawnId = 0;
            {
                std::lock_guard<std::mutex> guard(spawnedLock);
                auto const itr = spawnedGuids.find(guid);
                if (itr == spawnedGuids.end())
                    return 0;

                spawnId = itr->second;
            }

            auto const& spawns = guid.IsGameObject() ? gameObjectSpawns : creatureSpawns;
            auto const itr = spawns.find(spawnId);
            return itr == spawns.end() ? 0 : itr->second;
        }
    }

    void OnPlacedSpawned(Creature* creature)
    {
        // Spawn data has no equipment of its own, use the template's if there is one.
        if (Register(true, creature->GetEntry(), creature->GetGUID(), creature->GetSpawnId()))
            creature->LoadEquipment(1);
    }

    void OnPlacedSpawned(GameObject* go)
    {
        Register(false, go->GetEntry(), go->GetGUID(), go->GetSpawnId());
    }

    void OnPlacedRemoved(ObjectGuid guid)
    {
        std::lock_guard<std::mutex> guard(spawnedLock);
        spawnedGuids.erase(guid);
    }

    uint32 GetPlacedPlotId(ObjectGuid guid)
    {
        PlacedObject const* object = GetPlacedObject(FindObjectId(guid));
        return object ? object->plotId : 0;
    }

    void PickUpPlaced(Player* player, ObjectGuid guid)
    {
        uint32 const objectId = FindObjectId(guid);
        if (!objectId)
            return;

        std::string const refusal = PickUpObject(player, objectId);
        if (!refusal.empty())
            Tell(player, refusal);
    }
}
