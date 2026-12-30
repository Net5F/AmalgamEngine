#include "NonPlayerEntityLifetimeSystem.h"
#include "SimulationContext.h"
#include "Simulation.h"
#include "Database.h"
#include "Network.h"
#include "GraphicData.h"
#include "Name.h"
#include "Position.h"
#include "EntityInitScript.h"
#include "IsPlayerEntity.h"
#include "Collision.h"
#include "SystemMessage.h"
#include "ISimulationExtension.h"
#include "Log.h"

namespace AM
{
namespace WorldServer
{

NonPlayerEntityLifetimeSystem::NonPlayerEntityLifetimeSystem(
    const SimulationContext& inSimContext)
: world{inSimContext.simulation.getWorld()}
, network{inSimContext.network}
, graphicData{inSimContext.graphicData}
, extension{nullptr}
, entityReInitQueue{}
, entityInitRequestQueue{inSimContext.networkEventDispatcher}
, entityDeleteRequestQueue{inSimContext.networkEventDispatcher}
{
}

void NonPlayerEntityLifetimeSystem::processUpdateRequests()
{
    // Process any entities that are waiting for re-initialization.
    while (!(entityReInitQueue.empty())) {
        EntityInitRequest& queuedEntityInit{entityReInitQueue.front()};
        createEntity(queuedEntityInit);
        entityReInitQueue.pop();
    }

    // If we've been requested to create an entity, create it.
    EntityInitRequest entityCreateRequest{};
    while (entityInitRequestQueue.pop(entityCreateRequest)) {
        handleInitRequest(entityCreateRequest);
    }

    // If we've been requested to delete an entity, delete it.
    EntityDeleteRequest entityDeleteRequest{};
    while (entityDeleteRequestQueue.pop(entityDeleteRequest)) {
        handleDeleteRequest(entityDeleteRequest);
    }
}

void NonPlayerEntityLifetimeSystem::setExtension(
    ISimulationExtension* inExtension)
{
    extension = inExtension;
}

void NonPlayerEntityLifetimeSystem::handleInitRequest(
    const EntityInitRequest& entityInitRequest)
{
    // If the graphic set or rotation aren't valid, tell the user.
    // Note: We need to check these before destroying the entity below, so that
    //       a bad re-init request doesn't delete it.
    if (!(graphicData.findEntityGraphicSet(
            entityInitRequest.graphicState.graphicSetID))) {
        network.clientEndpoint.send(
            entityInitRequest.clientHandle,
            SystemMessage{"Failed to create entity: Invalid graphic set"});
        return;
    }
    else if (!(entityInitRequest.rotation.isValid())) {
        network.clientEndpoint.send(
            entityInitRequest.clientHandle,
            SystemMessage{"Failed to create entity: Invalid rotation"});
        return;
    }
    // If the project says the request isn't valid, do nothing.
    else if (!(extension->isEntityInitRequestValid(entityInitRequest))) {
        return;
    }

    // If the message contains a valid entity ID, re-initialize the given
    // entity.
    if (world.registry.valid(entityInitRequest.entity)) {
        // If the requested entity is a player entity, do nothing (we don't
        // allow clients to re-init player entities).
        if (world.registry.all_of<IsPlayerEntity>(entityInitRequest.entity)) {
            return;
        }

        // Destroy the entity.
        // Note: This will cause it to be removed from the entity locator,
        //       triggering ClientAOISystem to tell peers to delete it.
        //       Then, when we re-init it, ClientAOISystem will send them
        //       the new data. This ensures that we don't leave any old
        //       components.
        world.registry.destroy(entityInitRequest.entity);

        // Queue an init for next tick.
        entityReInitQueue.push(entityInitRequest);
    }
    else {
        // No ID, create a new entity and initialize it.
        createEntity(entityInitRequest);
    }
}

void NonPlayerEntityLifetimeSystem::handleDeleteRequest(
    const EntityDeleteRequest& entityDeleteRequest)
{
    // If the entity isn't valid or is a client, skip it.
    entt::entity entity{entityDeleteRequest.entity};
    if (!(world.registry.valid(entity))
        || world.registry.all_of<IsPlayerEntity>(entity)) {
        return;
    }
    // If the project says the request isn't valid, skip it.
    else if (!(extension->isEntityDeleteRequestValid(entityDeleteRequest))) {
        return;
    }

    world.registry.destroy(entity);
}

void NonPlayerEntityLifetimeSystem::createEntity(
    const EntityInitRequest& entityInitRequest)
{
    // Try to create the entity.
    entt::entity newEntity{world.createEntity(entityInitRequest.position,
                                              entityInitRequest.entity)};
    if (newEntity == entt::null) {
        network.clientEndpoint.send(
            entityInitRequest.clientHandle,
            SystemMessage{"Failed to create entity: Invalid position"});
        return;
    }

    // Try to add the graphic components. If it fails, destroy the entity.
    // Note: Entities without graphics aren't sent to clients, so if we left it
    //       alive, users wouldn't be able to see or delete it.
    if (!(world.addGraphicsComponents(newEntity,
                                      entityInitRequest.graphicState))) {
        world.registry.destroy(newEntity);
        network.clientEndpoint.send(
            entityInitRequest.clientHandle,
            SystemMessage{"Failed to create entity: Invalid position"});
        return;
    }

    // Add the rest of its components.
    world.registry.emplace<Name>(newEntity, entityInitRequest.name);
    // Note: This new Rotation value will be sync'd properly, since
    //       ClientAOISystem hasn't ran yet.
    world.registry.get<Rotation>(newEntity) = entityInitRequest.rotation;

    // Run the init script. If there was an error, tell the user.
    std::string resultString{
        world.runEntityInitScript(newEntity, entityInitRequest.initScript)};
    if (!(resultString.empty())) {
        network.clientEndpoint.send(entityInitRequest.clientHandle,
                                    SystemMessage{resultString});
    }
}

} // End namespace WorldServer
} // End namespace AM
