#pragma once

#include "EngineMessageType.h"
#include "EntityInit.h"
#include "entt/entity/registry.hpp"
#include <SDL3/SDL_stdinc.h>

namespace AM
{
/**
 * Contains a connection response, sent from the server to the client.
 */
struct ConnectionResponse {
    // The EngineMessageType enum value that this message corresponds to.
    // Declares this struct as a message that the Network can send and receive.
    static constexpr EngineMessageType MESSAGE_TYPE{
        EngineMessageType::ConnectionResponse};

    enum Result : Uint8 {
        /** The client was authenticated and added to the sim. */
        Success,
        /** The client's ticket was invalid, expired, or already used. */
        InvalidTicket,
        /** The server failed to validate the client's ticket (e.g. it
            couldn't reach AccountServer). */
        InternalError
    };
    Result result{Result::InternalError};

    // Note: The following fields are only valid if result == Success.

    /** The tick that the server is telling the client to assume. */
    Uint32 tickNum{0};

    /** The client's player entity: its sim ID, Position, and client-relevant
        components.
        Note: This is sent here instead of in an EntityInit, so the client has
              its player entity as soon as it's connected. The server doesn't
              send it in an EntityInit. */
    EntityInit::EntityData localPlayer{};

    /** The length, in chunks, of the tile map's X axis. */
    Uint16 mapXLengthChunks{0};

    /** The length, in chunks, of the tile map's Y axis. */
    Uint16 mapYLengthChunks{0};

    /** The length, in chunks, of the tile map's Z axis. */
    Uint16 mapZLengthChunks{0};
};

template<typename S>
void serialize(S& serializer, ConnectionResponse& connectionResponse)
{
    serializer.value1b(connectionResponse.result);
    serializer.value4b(connectionResponse.tickNum);
    serializer.object(connectionResponse.localPlayer);
    serializer.value2b(connectionResponse.mapXLengthChunks);
    serializer.value2b(connectionResponse.mapYLengthChunks);
    serializer.value2b(connectionResponse.mapZLengthChunks);
}

} // End namespace AM
