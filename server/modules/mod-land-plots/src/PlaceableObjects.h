/*
 * What players built on their plots: the item catalogue, the stored objects and their
 * in-memory spawns. Objects belong to a plot, not to a character. They are changed only
 * on the world thread (startup, addon requests, gossip, commands, deferred actions), never while maps
 * update, so map threads may read them without a lock.
 */
#ifndef MOD_LAND_PLOTS_PLACEABLE_OBJECTS_H
#define MOD_LAND_PLOTS_PLACEABLE_OBJECTS_H

#include "Define.h"
#include "LandBuild.h"
#include "Position.h"
#include <span>
#include <string>
#include <vector>

class Creature;
class GameObject;
class Item;
class Player;

namespace LandPlots
{
    struct Placeable
    {
        uint32 itemId;
        bool creature;
        uint32 entry;       // creature_template or gameobject_template entry
        float radius;       // footprint in yards
        std::string name;
    };

    struct PlacedObject
    {
        uint32 id = 0;
        uint32 plotId = 0;
        uint32 mapId = 0;
        Placeable const* placeable = nullptr;
        Position pos;
        ObjectGuid::LowType spawnId = 0;
    };

    // Reads the catalogue from the world database. Call before LoadPlacedObjects.
    void LoadPlaceables();
    [[nodiscard]] std::span<Placeable const> GetPlaceables();
    [[nodiscard]] Placeable const* FindPlaceable(uint32 itemId);

    void SetObjectLimit(uint32 limit);
    // Reads the objects from the characters database and spawns them.
    void LoadPlacedObjects();

    [[nodiscard]] PlacedObject const* GetPlacedObject(uint32 objectId);
    [[nodiscard]] std::vector<PlacedObject const*> GetPlotObjects(uint32 plotId);
    // The deed holder, or a GM in GM mode.
    [[nodiscard]] bool CanManagePlot(Player* player, uint32 plotId);

    // All of these check permission.
    void PlaceObject(Player* player, Item* item, Position pos);

    enum class ObjectAction
    {
        Forward,
        Back,
        Left,
        Right,
        Up,
        Down,
        TurnLeft,
        TurnRight,
        Bring,
        PickUp
    };

    constexpr uint32 OBJECT_STEPS = 3;    // small, medium, large

    // Moves, turns or takes back an object. Directions are relative to where the character faces.
    // The reason it was refused, or an empty string. step is 0 to OBJECT_STEPS - 1.
    std::string ActOnObject(Player* player, uint32 objectId, ObjectAction action, uint32 step);
    std::string PickUpObject(Player* player, uint32 objectId);

    // Keeps track of which spawned object is which.
    void OnPlacedSpawned(Creature* creature);
    void OnPlacedSpawned(GameObject* go);
    void OnPlacedRemoved(ObjectGuid guid);
}

#endif
