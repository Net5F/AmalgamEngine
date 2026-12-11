#include "EntityLifetimeSystem.h"
#include "EntityInitHelpers.h"
#include "SimulationContext.h"
#include "Simulation.h"
#include "World.h"
#include "Network.h"
#include "GraphicData.h"
#include "Log.h"
#include "entt/entity/registry.hpp"

namespace AM
{
namespace Client
{

EntityLifetimeSystem::EntityLifetimeSystem(
    const SimulationContext& inSimContext)
: simulation{inSimContext.simulation}
, world{inSimContext.simulation.getWorld()}
, graphicData{inSimContext.graphicData}
, entityInitQueue{inSimContext.networkEventDispatcher}
, entityDeleteQueue{inSimContext.networkEventDispatcher}
{
}

void EntityLifetimeSystem::processUpdates()
{
    // We want to process updates until we've either processed the desired
    // tick, or have run out of data.
    Uint32 desiredTick{simulation.getReplicationTick()};

    // Process any waiting EntityDelete messages, up to desiredTick.
    processEntityDeletes(desiredTick);

    // Process any waiting init messages, up to desiredTick.
    processEntityInits(desiredTick);
}

void EntityLifetimeSystem::processEntityDeletes(Uint32 desiredTick)
{
    entt::registry& registry{world.registry};

    // Delete the entities that left our AOI on this tick (or previous ticks).
    EntityDelete* entityDelete{entityDeleteQueue.peek()};
    while ((entityDelete != nullptr)
           && (entityDelete->tickNum <= desiredTick)) {
        if (registry.valid(entityDelete->entity)) {
            world.entityLocator.removeEntity(entityDelete->entity);
            world.collisionLocator.removeEntity(entityDelete->entity);
            registry.destroy(entityDelete->entity);

            LOG_INFO("Entity removed: %u. Desired tick: %u, Message tick: %u",
                     entityDelete->entity, desiredTick, entityDelete->tickNum);
        }
        else {
            LOG_FATAL("Asked to delete invalid entity: %u",
                      entityDelete->entity);
        }

        entityDeleteQueue.pop();
        entityDelete = entityDeleteQueue.peek();
    }
}

void EntityLifetimeSystem::processEntityInits(Uint32 desiredTick)
{
    // Construct the entities that entered our AOI on this tick (or previous
    // ticks).
    // Note: The local player isn't sent in an EntityInit. It comes in the
    //       ConnectionResponse (see ServerConnectionSystem).
    EntityInit* entityInit{entityInitQueue.peek()};
    while ((entityInit != nullptr) && (entityInit->tickNum <= desiredTick)) {
        for (const EntityInit::EntityData& entityData :
             entityInit->entityData) {
            entt::entity newEntity{EntityInitHelpers::createEntity(
                world, graphicData, entityData)};
            LOG_INFO("Peer entity added: %u. Message tick: %u", newEntity,
                     entityInit->tickNum);
        }

        entityInitQueue.pop();
        entityInit = entityInitQueue.peek();
    }
}

} // End namespace Client
} // End namespace AM
