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
        // Ids are unused items the client already knows, see mod_land_plots_placeable_items.sql.
        constexpr Placeable PLACEABLES[] =
        {
            { 4579,  false, 900200, 4.5f,  "tent" },
            { 3503,  false, 900201, 12.0f, "farmhouse" },
            { 4486,  true,  900200, 1.0f,  "smith" },
            { 42590, true,  900201, 1.0f,  "innkeeper" },
            { 32618, true,  900202, 1.0f,  "porter" },
            { 32551, false, 900202, 2.0f,  "table" },
            { 32553, false, 900203, 1.0f,  "chair" },
            { 45029, false, 900204, 2.0f,  "bench" },
            { 32554, false, 900205, 3.0f,  "bed" },
            { 32555, false, 900206, 1.5f,  "bookshelf" },
            { 32552, false, 900207, 1.0f,  "crate" },
            { 5438,  false, 900208, 0.5f,  "barrel" },
            { 23418, false, 900209, 1.5f,  "campfire" },
            { 23364, false, 900210, 1.5f,  "lamp post" },
            { 41749, false, 900211, 1.5f,  "banner" }
        };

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

        // The reason the object cannot stand there, or an empty string. plotId receives the plot.
        std::string CheckSpot(Player* player, Placeable const& placeable, Position const& pos, uint32& plotId)
        {
            if (player->IsInCombat() || !player->IsAlive())
                return "You cannot do this right now.";

            if (player->GetTransport() || player->GetMap()->Instanceable() ||
                !Acore::IsValidMapCoord(pos.GetPositionX(), pos.GetPositionY(), pos.GetPositionZ()))
                return "You cannot place this here.";

            if (player->GetExactDist(&pos) > MAX_PLACE_DISTANCE)
                return "That spot is too far away.";

            Plot const* plot = sLandPlotMgr->IsEnabled()
                ? sLandPlotMgr->FindPlotAt(player->GetMapId(), pos.GetPositionX(), pos.GetPositionY()) : nullptr;
            if (!plot)
                return "You can only place this inside a land plot.";

            if (!CanManagePlot(player, plot->id))
                return "Only the holder of the deed may build on this plot.";

            if (!ContainsCircle(plot->corners, { pos.GetPositionX(), pos.GetPositionY() }, placeable.radius))
                return "Too close to the boundary: the whole object must be inside the plot.";

            plotId = plot->id;
            return "";
        }

        // Returns the object if it exists and the player may manage it.
        PlacedObject* FindManaged(Player* player, uint32 objectId)
        {
            auto const itr = objects.find(objectId);
            if (itr == objects.end())
            {
                Tell(player, "It is not there anymore.");
                return nullptr;
            }

            if (!CanManagePlot(player, itr->second.plotId))
            {
                Tell(player, "Only the holder of the deed may do this.");
                return nullptr;
            }

            return &itr->second;
        }

        void Respawn(PlacedObject& object, uint32 mapId, Position const& pos)
        {
            Despawn(object);
            object.mapId = mapId;
            object.pos = pos;
            Spawn(object);
            CharacterDatabase.Execute("UPDATE `mod_land_object` SET `map` = {}, `x` = {}, `y` = {}, `z` = {}, "
                "`o` = {} WHERE `id` = {}", object.mapId, pos.GetPositionX(), pos.GetPositionY(), pos.GetPositionZ(),
                pos.GetOrientation(), object.id);
        }
    }

    std::span<Placeable const> GetPlaceables()
    {
        return PLACEABLES;
    }

    Placeable const* FindPlaceable(uint32 itemId)
    {
        for (Placeable const& placeable : PLACEABLES)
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

    uint32 FindNearestManaged(Player* player, float maxDistance)
    {
        uint32 nearest = 0;
        for (auto const& [id, object] : objects)
        {
            if (object.mapId != player->GetMapId())
                continue;

            float const distance = player->GetExactDist2d(&object.pos);
            if (distance > maxDistance || !CanManagePlot(player, object.plotId))
                continue;

            nearest = id;
            maxDistance = distance;
        }

        return nearest;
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

        if (CountPlotObjects(plotId) >= objectLimit)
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

    void MoveObject(Player* player, uint32 objectId, Position pos)
    {
        PlacedObject* object = FindManaged(player, objectId);
        if (!object)
            return;

        uint32 plotId = 0;
        std::string refusal = CheckSpot(player, *object->placeable, pos, plotId);
        if (refusal.empty() && plotId != object->plotId)
            refusal = "It belongs to another plot.";

        if (!refusal.empty())
        {
            Tell(player, refusal);
            return;
        }

        pos.SetOrientation(object->pos.GetOrientation());
        Respawn(*object, player->GetMapId(), pos);
        Tell(player, Acore::StringFormat("You moved the {}.", object->placeable->name));
    }

    void RotateObject(Player* player, uint32 objectId, float angle)
    {
        PlacedObject* object = FindManaged(player, objectId);
        if (!object)
            return;

        Position pos = object->pos;
        pos.SetOrientation(WrapAngle(pos.GetOrientation() + angle));
        Respawn(*object, object->mapId, pos);
    }

    void PickUpObject(Player* player, uint32 objectId)
    {
        PlacedObject* object = FindManaged(player, objectId);
        if (!object)
            return;

        Placeable const& placeable = *object->placeable;
        ItemPosCountVec dest;
        if (player->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, placeable.itemId, 1) != EQUIP_ERR_OK)
        {
            Tell(player, "Make room in your bags first.");
            return;
        }

        Item* item = player->StoreNewItem(dest, placeable.itemId, true);
        if (!item)
            return;

        player->SendNewItem(item, 1, true, false);
        Despawn(*object);

        // The item enters the bags and the record goes away in one transaction.
        CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
        player->SaveInventoryAndGoldToDB(trans);
        trans->Append("DELETE FROM `mod_land_object` WHERE `id` = {}", objectId);
        CharacterDatabase.CommitTransaction(trans);
        objects.erase(objectId);

        Tell(player, Acore::StringFormat("You picked up the {}.", placeable.name));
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
            bool const ours = std::any_of(std::begin(PLACEABLES), std::end(PLACEABLES),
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
        if (uint32 const objectId = FindObjectId(guid))
            PickUpObject(player, objectId);
    }
}
