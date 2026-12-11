#include "EntityInitHelpers.h"
#include "World.h"
#include "GraphicData.h"
#include "PreviousPosition.h"
#include "Collision.h"
#include "CollisionBitSets.h"
#include "Rotation.h"
#include "Input.h"
#include "UserConfig.h"
#include "Camera.h"
#include "Inventory.h"
#include "InputHistory.h"
#include "NeedsAdjacentChunks.h"
#include "ClientGraphicState.h"
#include "GraphicState.h"
#include "SDLHelpers.h"
#include "Transforms.h"
#include "Config.h"
#include "Log.h"
#include "entt/entity/registry.hpp"
#include <variant>

namespace AM
{
namespace Client
{

entt::entity
    EntityInitHelpers::createEntity(World& world,
                                    const GraphicData& graphicData,
                                    const EntityInit::EntityData& entityData)
{
    entt::registry& registry{world.registry};

    // Create the entity.
    entt::entity newEntity{registry.create(entityData.entity)};
    if (newEntity != entityData.entity) {
        LOG_FATAL("Created entity ID doesn't match received entity ID. "
                  "Created: %u, received: %u",
                  newEntity, entityData.entity);
    }

    // All entities have a position.
    registry.emplace<Position>(newEntity, entityData.position);
    world.entityLocator.updateEntity(newEntity, entityData.position);

    // Add any replicated components that the server sent.
    for (const ReplicatedComponent& componentVariant : entityData.components) {
        std::visit(
            [&](const auto& component) {
                using T = std::decay_t<decltype(component)>;
                registry.emplace<T>(newEntity, component);
            },
            componentVariant);
    }

    // Add any client-only or non-replicated components.
    // Note: Be careful with holding onto references here. If components
    //       are added to the same group, the ref will be invalidated.

    // Entities with an Input are capable of movement, so we add a
    // PreviousPosition. They'll also have an auto-replicated Movement,
    // MovementModifiers, and Rotation.
    if (registry.all_of<Input>(newEntity)) {
        const Position& position{registry.get<Position>(newEntity)};
        registry.emplace<PreviousPosition>(newEntity, position);
    }

    // When entities have a GraphicState, the server gives them a Collision.
    // It isn't replicated, so we add it manually.
    if (const auto* graphicState{registry.try_get<GraphicState>(newEntity)}) {
        // Note: Entity collision always comes from its Idle South graphic.
        const EntityGraphicSet& graphicSet{
            graphicData.getEntityGraphicSet(graphicState->graphicSetID)};

        // Add the Collision.
        const BoundingBox& modelBounds{graphicSet.getCollisionModelBounds()};
        const Position& position{registry.get<Position>(newEntity)};
        const Collision& collision{registry.emplace<Collision>(
            newEntity, modelBounds,
            Transforms::modelToWorldEntity(modelBounds, position))};

        // Entities with Collision get added to the locator.
        // Note: We assume that an entity with GraphicState always has a
        //       Collision and CollisionBitSets.
        const CollisionBitSets& collisionBitSets{
            registry.get<CollisionBitSets>(newEntity)};
        world.collisionLocator.updateEntity(
            newEntity, collision.worldBounds,
            collisionBitSets.getCollisionLayers());

        // Entities with GraphicState also get a ClientGraphicState.
        // Set it to match the entity's Rotation, or South if it has none.
        Rotation::Direction graphicDirection{Rotation::Direction::South};
        if (const auto* rotation{registry.try_get<Rotation>(newEntity)}) {
            graphicDirection = rotation->direction;
        }
        registry.emplace<ClientGraphicState>(newEntity, EntityGraphicType::Idle,
                                             graphicDirection);
    }

    return newEntity;
}

void EntityInitHelpers::finishLocalPlayer(World& world)
{
    entt::registry& registry{world.registry};
    entt::entity localPlayerEntity{world.localPlayerEntity};

    // TODO: Switch to logical screen size and do scaling in Renderer.
    UserConfig& userConfig{UserConfig::get()};
    const Position& position{registry.get<Position>(localPlayerEntity)};
    registry.emplace<Camera>(
        localPlayerEntity, Camera::CenterOnEntity, position,
        PreviousPosition{position}, BoundingBox{},
        SDLHelpers::rectToFRect(userConfig.getWindowSize()),
        Config::ZOOM_LEVELS[Config::DEFAULT_ZOOM_LEVEL_INDEX]);

    registry.emplace<Inventory>(localPlayerEntity);
    registry.emplace<InputHistory>(localPlayerEntity);

    // Flag that we need to request all map data.
    registry.emplace<NeedsAdjacentChunks>(localPlayerEntity);
}

} // End namespace Client
} // End namespace AM
