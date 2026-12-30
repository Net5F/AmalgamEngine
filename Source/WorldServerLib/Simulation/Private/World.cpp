#include "World.h"
#include "SimulationContext.h"
#include "Simulation.h"
#include "Network.h"
#include "GraphicData.h"
#include "ItemData.h"
#include "CastableData.h"
#include "EnttGroups.h"
#include "EntityInitLua.h"
#include "ItemInitLua.h"
#include "Database.h"
#include "ClientSimData.h"
#include "AccountRole.h"
#include "AccountRoleHelpers.h"
#include "InRangeInitComponentList.h"
#include "Position.h"
#include "PreviousPosition.h"
#include "Movement.h"
#include "MovementModifiers.h"
#include "GraphicState.h"
#include "Collision.h"
#include "CollisionBitSets.h"
#include "EntityInitScript.h"
#include "StableID.h"
#include "Transforms.h"
#include "SharedConfig.h"
#include "Config.h"
#include "StringHelpers.h"
#include "Timer.h"
#include "Log.h"
#include "AMAssert.h"
#include "sol/sol.hpp"
#include "fmt/format.h"

namespace AM
{
namespace WorldServer
{

World::World(const SimulationContext& inSimContext)
: registry{}
, entityLocator{registry}
, collisionLocator{}
, tileMap{inSimContext.graphicData, collisionLocator}
, pathfinder{registry, collisionLocator}
, globalStoredValueMap{}
, inventoryHelper{*this, inSimContext.network, inSimContext.itemData}
, castHelper{inSimContext.simulation, inSimContext.itemData,
             inSimContext.castableData}
, loadHelper{*this, inSimContext.simulation, inSimContext.itemData,
             inSimContext.graphicData}
, saveHelper{*this, inSimContext.simulation}
, accountSaveQueue{inSimContext.networkEventDispatcher,
                   inSimContext.network.accountEndpoint}
, database{std::make_unique<Database>()}
, clientHandleMap{}
, stableIDMap{}
, graphicData{inSimContext.graphicData}
, entityInitLua{inSimContext.simulation.getEntityInitLua()}
, itemInitLua{inSimContext.simulation.getItemInitLua()}
, workStringID{}
, randomDevice{}
, generator{randomDevice()}
, xDistribution{Config::SPAWN_POINT_RANDOM_MIN_X,
                Config::SPAWN_POINT_RANDOM_MAX_X}
, yDistribution{Config::SPAWN_POINT_RANDOM_MIN_Y,
                Config::SPAWN_POINT_RANDOM_MAX_Y}
, stableIDGenerator{(static_cast<std::uint64_t>(randomDevice()) << 32)
                    | randomDevice()}
, groupX{}
, groupY{}
, columnIndex{0}
, rowIndex{0}
{
    // Initialize our entt groups.
    EnttGroups::init(registry);

    // Calc our group spawn point starting position. We add padding to make
    // sure they don't clip the North or West edges of the map.
    TileExtent tileMapExtent{tileMap.getTileExtent()};
    groupX
        = tileMapExtent.x * static_cast<float>(SharedConfig::TILE_WORLD_WIDTH)
          + Config::SPAWN_POINT_GROUP_PADDING_X;
    groupY
        = tileMapExtent.y * static_cast<float>(SharedConfig::TILE_WORLD_WIDTH)
          + Config::SPAWN_POINT_GROUP_PADDING_Y;

    // Allocate the entity locator grid.
    entityLocator.setGridSize(tileMap.getTileExtent());

    // Build the nav grid from the loaded map.
    Timer navGridTimer{};
    pathfinder.init(tileMap.getTileExtent());
    LOG_INFO("Built nav grid in {:.0f}ms.", (navGridTimer.getTime() * 1000));

    // When an entity is destroyed, do any necessary cleanup.
    registry.on_destroy<entt::entity>().connect<&World::onEntityDestroyed>(
        this);

    // Keep stableIDMap in sync with StableID components.
    // Note: We use signals instead of updating the map in setStableID() so
    //       that loaded components and destroyed entities are also handled.
    registry.on_construct<StableID>().connect<&World::onStableIDConstructed>(
        this);
    registry.on_destroy<StableID>().connect<&World::onStableIDDestroyed>(this);
}

World::~World() = default;

entt::entity World::getPlayerEntity(ConnectionHandle clientHandle)
{
    // Find the entity ID associated with the given client handle.
    auto it{clientHandleMap.find(clientHandle)};
    if (it == clientHandleMap.end()) {
        // Client doesn't exist (may have disconnected).
        return entt::null;
    }

    return it->second;
}

entt::entity World::getAccountEntity(Sint64 accountID)
{
    auto it{accountEntityMap.find(accountID)};
    if ((it == accountEntityMap.end()) || !(registry.valid(it->second))) {
        // The account has no entity in the world.
        return entt::null;
    }

    return it->second;
}

bool World::hasPermission(ConnectionHandle clientHandle,
                          AccountPermission permission) const
{
    auto it{clientHandleMap.find(clientHandle)};
    if (it == clientHandleMap.end()) {
        return false;
    }

    const AccountRole& accountRole{registry.get<AccountRole>(it->second)};
    return AccountRoleHelpers::getRoleOrDefault(accountRole.roleID)
        .hasPermission(permission);
}

bool World::teleportEntity(entt::entity entity, const Vector3& newPosition)
{
    auto movementGroup{EnttGroups::getMovementGroup(registry)};

    auto [position, collision] = movementGroup.get<Position, Collision>(entity);
    position = newPosition;
    collision.worldBounds
        = Transforms::modelToWorldEntity(collision.modelBounds, position);

    // If the entity is movement-enabled, update its previous position.
    // This will make it teleport straight to the new position instead of
    // lerping there.
    if (PreviousPosition
        * prevPosition{registry.try_get<PreviousPosition>(entity)}) {
        *prevPosition = position;
    }

    // Flag that the entity's movement state needs to be synced.
    // (movement state is auto-synced when Input is dirtied).
    registry.patch<Input>(entity, [](auto&) {});

    // TODO: Check if valid and return false if not.
    return true;
}

entt::entity World::createEntity(const Position& position,
                                 entt::entity entityHint)
{
    // If the position is outside of the tile map, fail.
    // Note: The entity locator treats this as an error, but our callers may
    //       be passing in bad data (e.g. from a script or a save), so we
    //       check it here and fail safely.
    if (!(tileMap.getTileExtent().contains(position))) {
        LOG_WARN("Tried to create entity outside of the tile map. "
                 "Position: ({:.4f}, {:.4f}, {:.4f})",
                 position.x, position.y, position.z);
        return entt::null;
    }

    // Create the new entity.
    entt::entity newEntity{entt::null};
    if (entityHint != entt::null) {
        newEntity = registry.create(entityHint);
    }
    else {
        newEntity = registry.create();
    }

    // Add InRangeInitComponentList first so it gets updated as we add others.
    registry.emplace<InRangeInitComponentList>(newEntity);

    // Add Position (all entities have a Position).
    registry.emplace<Position>(newEntity, position);

    // Try to add the entity to the locator. If it fails, destroy the entity
    // and return null.
    if (!(entityLocator.updateEntity(newEntity, position))) {
        registry.destroy(newEntity);
        return entt::null;
    }

    return newEntity;
}

bool World::addGraphicsComponents(entt::entity entity,
                                  const GraphicState& graphicState)
{
    // Note: We only add entities to the locator (and replicate them to clients)
    //       if they have a GraphicState. If we ever need to replicate
    //       entities that don't have GraphicState, revisit this.
    //       Similarly, if we ever need to add GraphicState without Collision,
    //       we'll need to revisit this.

    // Use the current graphic as the entity's collision bounds.
    const EntityGraphicSet& graphicSet{
        graphicData.getEntityGraphicSet(graphicState.graphicSetID)};
    const BoundingBox& modelBounds{graphicSet.getCollisionModelBounds()};
    const Position& position{registry.get<Position>(entity)};
    BoundingBox worldBounds{
        Transforms::modelToWorldEntity(modelBounds, position)};

    // If the collision would be outside of the tile map, fail.
    // Note: The collision locator treats this as an error, but our callers
    //       may be passing in bad data (e.g. from a script or a save), so we
    //       check it here and fail safely.
    if (!(tileMap.getTileExtent().contains(worldBounds))) {
        LOG_WARN("Tried to add graphics components to entity {}, but "
                 "its collision would be outside of the tile map.",
                 entity);
        return false;
    }

    const Collision& collision{
        registry.emplace<Collision>(entity, modelBounds, worldBounds)};
    const CollisionBitSets& collisionBitSets{
        registry.emplace<CollisionBitSets>(entity, entity, registry)};

    bool rotationAdded{false};
    if (!(registry.all_of<Rotation>(entity))) {
        registry.emplace<Rotation>(entity);
        rotationAdded = true;
    }

    // Try to add the Collision to the locator. If it fails, revert the
    // changes and return false.
    if (!(collisionLocator.updateEntity(
            entity, collision.worldBounds,
            collisionBitSets.getCollisionLayers()))) {
        registry.erase<Collision, CollisionBitSets>(entity);
        if (rotationAdded) {
            registry.erase<Rotation>(entity);
        }
        return false;
    }

    // Add the GraphicState.
    registry.emplace<GraphicState>(entity, graphicState);

    return true;
}

void World::addMovementComponents(entt::entity entity)
{
    if (!(registry.all_of<Input>(entity))) {
        registry.emplace<Input>(entity);
    }

    if (!(registry.all_of<PreviousPosition>(entity))) {
        // Note: All entities have a Position component.
        registry.emplace<PreviousPosition>(entity,
                                           registry.get<Position>(entity));
    }

    if (!(registry.all_of<Movement>(entity))) {
        registry.emplace<Movement>(entity);
    }

    if (!(registry.all_of<MovementModifiers>(entity))) {
        registry.emplace<MovementModifiers>(entity);
    }

    // Note: We add Rotation as part of movement (instead of just graphics),
    //       because it may be useful at some point to have a non-graphical
    //       entity that is movement-enabled and can face a direction.
    if (!(registry.all_of<Rotation>(entity))) {
        registry.emplace<Rotation>(entity);
    }
}

std::string World::runEntityInitScript(entt::entity entity,
                                       const EntityInitScript& initScript)
{
    // Run the given script on the given entity.
    entityInitLua.selfEntity = entity;
    auto result{entityInitLua.luaState.script(initScript.script,
                                              &sol::script_pass_on_error)};

    // If the init script ran successfully, save it.
    std::string returnString{""};
    if (result.valid()) {
        registry.emplace<EntityInitScript>(entity, initScript);
    }
    else {
        // Error while running the init script. Keep the entity alive (so the
        // user can try again) and return the error.
        sol::error err = result;
        returnString = err.what();
    }

    return returnString;
}

std::string World::runItemInitScript(Item& item, std::string_view initScript)
{
    // Run the given script on the given item.
    itemInitLua.selfItem = &item;
    auto result{
        itemInitLua.luaState.script(initScript, &sol::script_pass_on_error)};

    // If the init script failed, return the error.
    std::string returnString{""};
    if (!(result.valid())) {
        // Error while running the init script. Return the error.
        sol::error err = result;
        returnString = err.what();
    }

    return returnString;
}

bool World::storeGlobalValue(std::string_view stringID, Uint32 newValue)
{
    // Derive string ID in case the user accidentally passed a display name.
    StringHelpers::deriveStringID(stringID, workStringID);

    // If we're setting the value to 0, don't add it to the map (default values
    // don't need to be stored).
    if (newValue == 0) {
        // If the value already exists, erase it.
        auto valueIt{globalStoredValueMap.find(workStringID)};
        if (valueIt != globalStoredValueMap.end()) {
            globalStoredValueMap.erase(valueIt);
        }

        return true;
    }

    // If the value already exists, overwrite it.
    auto valueIt{globalStoredValueMap.find(workStringID)};
    if (valueIt != globalStoredValueMap.end()) {
        valueIt->second = newValue;
        return true;
    }

    // Value doesn't exist. Check that we can add it.
    if ((workStringID.size() > MAX_GLOBAL_STORED_VALUE_STRING_ID_LENGTH)
        || (globalStoredValueMap.size() >= MAX_GLOBAL_STORED_VALUES)) {
        return false;
    }

    globalStoredValueMap.emplace(workStringID, newValue);
    return true;
}

bool World::setStableID(entt::entity entity, std::string_view stableID)
{
    // Derive string ID in case the user accidentally passed a display name.
    StringHelpers::deriveStringID(stableID, workStringID);
    if (workStringID.empty() || (workStringID.size() > StableID::MAX_LENGTH)) {
        return false;
    }

    // Reject the prefix that's reserved for assignUniqueStableID().
    if (workStringID.starts_with(StableID::UNIQUE_PREFIX)) {
        return false;
    }

    // If the ID is already in use, only succeed if this entity is the holder.
    auto stableIDIt{stableIDMap.find(workStringID)};
    if (stableIDIt != stableIDMap.end()) {
        return (stableIDIt->second == entity);
    }

    // Replace the entity's ID (our signal handlers will update stableIDMap).
    registry.remove<StableID>(entity);
    registry.emplace<StableID>(entity, workStringID);

    return true;
}

const std::string& World::assignUniqueStableID(entt::entity entity)
{
    // Generate a random ID. Regenerate on the (astronomically unlikely)
    // chance that it's already in use.
    do {
        workStringID = fmt::format("{}{:016x}", StableID::UNIQUE_PREFIX,
                                   stableIDGenerator());
    } while (stableIDMap.contains(workStringID));

    // Replace the entity's ID (our signal handlers will update stableIDMap).
    registry.remove<StableID>(entity);
    return registry.emplace<StableID>(entity, workStringID).value;
}

entt::entity World::getEntityByStableID(std::string_view stableID)
{
    // Derive string ID in case the user accidentally passed a display name.
    StringHelpers::deriveStringID(stableID, workStringID);

    auto stableIDIt{stableIDMap.find(workStringID)};
    if (stableIDIt == stableIDMap.end()) {
        return entt::null;
    }

    return stableIDIt->second;
}

Uint32 World::getStoredValue(std::string_view stringID)
{
    // Derive string ID in case the user accidentally passed a display name.
    StringHelpers::deriveStringID(stringID, workStringID);

    // If the value exists, return it.
    auto valueIt{globalStoredValueMap.find(workStringID)};
    if (valueIt != globalStoredValueMap.end()) {
        return valueIt->second;
    }

    // Value doesn't exist. Return the default.
    return 0;
}

Position World::getSpawnPoint()
{
    switch (Config::SPAWN_STRATEGY) {
        case SpawnStrategy::Fixed: {
            return {Config::SPAWN_POINT_FIXED_X, Config::SPAWN_POINT_FIXED_Y,
                    0.1f};
        }
        case SpawnStrategy::Random: {
            return {xDistribution(generator), yDistribution(generator), 0.1f};
        }
        case SpawnStrategy::Grouped: {
            return getGroupedSpawnPoint();
        }
        default: {
            LOG_FATAL("Invalid spawn strategy.");
            return {};
        }
    }
}

void World::load()
{
    // Load our saved non-player entities.
    loadHelper.loadNonPlayerEntities();

    // Load our saved item definitions.
    loadHelper.loadItems();

    // Load our saved global stored values.
    loadHelper.loadGlobalStoredValues();
}

Position World::getGroupedSpawnPoint()
{
    static constexpr float TILE_WIDTH{SharedConfig::TILE_WORLD_WIDTH};

    // Calculate the next spawn point.
    Position spawnPoint{groupX, groupY, 0.1f};
    spawnPoint.x += (columnIndex * Config::SPAWN_POINT_GROUP_PADDING_X);
    spawnPoint.y += (rowIndex * Config::SPAWN_POINT_GROUP_PADDING_Y);

    // Increment our column. If it wrapped, increment our row.
    columnIndex = ((columnIndex + 1) % Config::SPAWN_POINT_GROUP_COLUMNS);
    unsigned int previousRow{rowIndex};
    if (columnIndex == 0) {
        rowIndex = ((rowIndex + 1) % Config::SPAWN_POINT_GROUP_ROWS);
    }

    // If the row wrapped, increment our group position.
    if (previousRow > rowIndex) {
        // The width of a full group of entities. We add one extra padding to
        // make sure they don't clip the Eastern edge of the map.
        const float GROUP_WIDTH{Config::SPAWN_POINT_GROUP_PADDING_X
                                    * Config::SPAWN_POINT_GROUP_COLUMNS
                                + Config::SPAWN_POINT_GROUP_PADDING_X};

        // Increment the group X offset.
        groupX += Config::SPAWN_POINT_GROUP_OFFSET_X;

        // If the new group would go off the East edge of the map, reset the
        // X offset and increment the Y offset.
        TileExtent tileMapExtent{tileMap.getTileExtent()};
        float tileMapMaxX{tileMapExtent.xMax() * TILE_WIDTH};
        if ((groupX + GROUP_WIDTH) > tileMapMaxX) {
            groupX = tileMapExtent.x * TILE_WIDTH
                     + Config::SPAWN_POINT_GROUP_PADDING_X;
            groupY += Config::SPAWN_POINT_GROUP_OFFSET_Y;
        }

        columnIndex = 0;
        rowIndex = 0;
    }

    return spawnPoint;
}

void World::onEntityDestroyed(entt::entity entity)
{
    // Note: Only ClientConnectionSystem should be destroying player entities,
    //       so we don't handle clientHandleMap cleanup here.

    // Remove it from the locators.
    // Note: Player entities could easily be removed where we delete them, but
    //       non-player entities may be deleted at any point by project code, so
    //       we handle it here to avoid bugs.
    entityLocator.removeEntity(entity);
    collisionLocator.removeEntity(entity);

    // If the entity is in the database, delete it (does nothing if it isn't).
    // Note: This is to delete non-player entities, since they get persisted.
    database->deleteEntityData(entity);
}

void World::onStableIDConstructed(entt::entity entity)
{
    const StableID& stableID{registry.get<StableID>(entity)};
    auto [stableIDIt, inserted]
        = stableIDMap.try_emplace(stableID.value, entity);

    // Note: setStableID() prevents duplicates, so this can only happen if
    //       the component was added directly or bad data was loaded.
    if (!inserted && (stableIDIt->second != entity)) {
        LOG_ERROR("Entity {} was given stable ID \"{}\", but it's already in "
                  "use by entity {}.",
                  entity, stableID.value, stableIDIt->second);
    }
}

void World::onStableIDDestroyed(entt::entity entity)
{
    // Note: on_destroy is called before the component is removed, so it's
    //       still accessible.
    const StableID& stableID{registry.get<StableID>(entity)};

    // Only erase the entry if this entity holds it (if a duplicate ID was
    // rejected in onStableIDConstructed(), another entity may hold it).
    auto stableIDIt{stableIDMap.find(stableID.value)};
    if ((stableIDIt != stableIDMap.end()) && (stableIDIt->second == entity)) {
        stableIDMap.erase(stableIDIt);
    }
}

} // namespace WorldServer
} // namespace AM
