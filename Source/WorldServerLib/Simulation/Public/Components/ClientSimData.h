#pragma once

#include "NetworkDefs.h"
#include "entt/fwd.hpp"
#include <string>
#include <vector>

namespace AM
{
namespace WorldServer
{
/**
 * Holds all client-related sim data.
 *
 * If you need to tell if an entity is a player entity or not, favor checking
 * for IsPlayerEntity over this. IsPlayerEntity gets replicated to the clients,
 * so it's more expected to see.
 */
struct ClientSimData {
    /** The handle of this client's connection.
        We track this here so the sim knows where to send messages related to
        the entity.
        We also use this to remove the entity from the sim when the Client
        disconnects.
        Note: While the client is logging out (disconnected, but the entity
              hasn't been removed yet), this will be NULL_CONNECTION_HANDLE. */
    ConnectionHandle clientHandle{};

    /** The ID of the account that this client is logged in to. */
    Sint64 accountID{0};

    /** The username of the account that this client is logged in to. */
    std::string username{};

    /** Tracks the entities that are in range of this client's player entity.
        Note: This always includes the player entity itself, to avoid it being
              seen as a new entry and an EntityInit being sent for it (it's
              already handled by ConnectionResponse). */
    std::vector<entt::entity> entitiesInAOI{};
};

} // namespace WorldServer
} // namespace AM
