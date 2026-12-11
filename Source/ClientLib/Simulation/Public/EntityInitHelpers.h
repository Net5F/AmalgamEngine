#pragma once

#include "EntityInit.h"
#include "entt/fwd.hpp"

namespace AM
{
namespace Client
{
class World;
class GraphicData;

/**
 * Shared static functions for constructing entities from the state that the
 * server sends us.
 *
 * Used by EntityLifetimeSystem for entities that enter our AOI, and by
 * ServerConnectionSystem for the local player (which arrives in the
 * ConnectionResponse).
 */
class EntityInitHelpers
{
public:
    /**
     * Creates the given entity, adds its replicated components, and adds any
     * client-only components that it needs.
     *
     * @return The new entity.
     */
    static entt::entity createEntity(World& world,
                                     const GraphicData& graphicData,
                                     const EntityInit::EntityData& entityData);

    /**
     * Adds the client-only components that are specific to the local player
     * (Camera, Inventory, etc).
     *
     * world.localPlayerEntity must already be created.
     */
    static void finishLocalPlayer(World& world);
};

} // End namespace Client
} // End namespace AM
