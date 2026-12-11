#pragma once

#include "EntityInit.h"
#include "entt/fwd.hpp"

namespace AM
{
namespace WorldServer
{

/**
 * Shared static functions for sending entity state to clients when it comes
 * into their area of interest.
 */
class AOIHelpers
{
public:
    /**
     * Returns the given entity's ID, Position, and client-relevant
     * (InRangeInit) components, ready to send to a client.
     *
     * Used when an entity enters a client's AOI, and to send a newly connected
     * client its own player entity.
     */
    static EntityInit::EntityData getEntityData(const entt::registry& registry,
                                                entt::entity entity);
};

} // namespace WorldServer
} // namespace AM
