#include "ComponentChangeSystem.h"
#include "SimulationContext.h"
#include "Simulation.h"
#include "Network.h"
#include "GraphicData.h"
#include "CollisionBitSets.h"
#include "Position.h"
#include "Collision.h"
#include "Input.h"
#include "ClientSimData.h"
#include "IsPlayerEntity.h"
#include "ISimulationExtension.h"
#include "Transforms.h"
#include "Log.h"
#include "tracy/Tracy.hpp"

namespace AM
{
namespace WorldServer
{
ComponentChangeSystem::ComponentChangeSystem(
    const SimulationContext& inSimContext)
: world{inSimContext.simulation.getWorld()}
, network{inSimContext.network}
, graphicData{inSimContext.graphicData}
, extension{nullptr}
, entityNameChangeRequestQueue{inSimContext.networkEventDispatcher}
, graphicStateChangeRequestQueue{inSimContext.networkEventDispatcher}
{
    world.registry.on_update<GraphicState>()
        .connect<&ComponentChangeSystem::onGraphicStateUpdated>(this);
    world.registry.on_update<CollisionBitSets>()
        .connect<&ComponentChangeSystem::onCollisionBitSetsUpdated>(this);
}

void ComponentChangeSystem::processChangeRequests()
{
    ZoneScoped;

    entt::registry& registry{world.registry};

    // Process any waiting update requests.
    EntityNameChangeRequest nameChangeRequest{};
    while (entityNameChangeRequestQueue.pop(nameChangeRequest)) {
        // If the entity isn't valid or doesn't have a name, skip it.
        if (!(registry.valid(nameChangeRequest.entity))
            || !(registry.all_of<Name>(nameChangeRequest.entity))) {
            continue;
        }
        // If the project says the request isn't valid, skip it.
        else if (!(extension->isEntityNameChangeRequestValid(
                     nameChangeRequest))) {
            continue;
        }

        registry.replace<Name>(nameChangeRequest.entity,
                               nameChangeRequest.name);
    }

    GraphicStateChangeRequest graphicStateChangeRequest{};
    while (graphicStateChangeRequestQueue.pop(graphicStateChangeRequest)) {
        // If the entity isn't valid or doesn't have graphics, skip it.
        if (!(registry.valid(graphicStateChangeRequest.entity))
            || !(registry.all_of<GraphicState>(
                graphicStateChangeRequest.entity))) {
            continue;
        }
        // If the graphic set doesn't exist, skip it.
        else if (!(graphicData.findEntityGraphicSet(
                     graphicStateChangeRequest.graphicState.graphicSetID))) {
            continue;
        }
        // If the project says the request isn't valid, skip it.
        else if (!(extension->isGraphicStateChangeRequestValid(
                     graphicStateChangeRequest))) {
            continue;
        }

        registry.replace<GraphicState>(graphicStateChangeRequest.entity,
                                       graphicStateChangeRequest.graphicState);
    }
}

void ComponentChangeSystem::setExtension(ISimulationExtension* inExtension)
{
    extension = inExtension;
}

void ComponentChangeSystem::onGraphicStateUpdated(entt::registry& registry,
                                                  entt::entity entity)
{
    // Since the graphic state was updated, we need to update the entity's
    // collision.
    auto [position, graphicState]
        = registry.get<Position, GraphicState>(entity);
    const EntityGraphicSet& graphicSet{
        graphicData.getEntityGraphicSet(graphicState.graphicSetID)};

    // Note: We assume that an entity with GraphicState always has a
    //       Collision and CollisionBitSets.
    const BoundingBox& modelBounds{graphicSet.getCollisionModelBounds()};
    const Collision& collision{
        registry.patch<Collision>(entity, [&](Collision& collision) {
            collision.modelBounds = modelBounds;
            collision.worldBounds
                = Transforms::modelToWorldEntity(modelBounds, position);
        })};

    // Update their collision in the locator.
    const CollisionBitSets& collisionBitSets{
        registry.get<CollisionBitSets>(entity)};
    world.collisionLocator.updateEntity(entity, collision.worldBounds,
                                        collisionBitSets.getCollisionLayers());
}

void ComponentChangeSystem::onCollisionBitSetsUpdated(entt::registry& registry,
                                                      entt::entity entity)
{
    // Note: We assume that an entity with a CollisionBitSets always has a
    //       Collision.
    const auto [collision, collisionBitSets]
        = registry.get<Collision, CollisionBitSets>(entity);
    world.collisionLocator.updateEntity(entity, collision.worldBounds,
                                        collisionBitSets.getCollisionLayers());
}

} // namespace WorldServer
} // namespace AM