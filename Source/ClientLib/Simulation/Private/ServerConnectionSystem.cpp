#include "ServerConnectionSystem.h"
#include "EntityInitHelpers.h"
#include "SimulationContext.h"
#include "Simulation.h"
#include "World.h"
#include "Network.h"
#include "GraphicData.h"
#include "SimulationStarted.h"
#include "SimulationStopped.h"
#include "Name.h"
#include "Inventory.h"
#include "PreviousPosition.h"
#include "Position.h"
#include "Movement.h"
#include "MovementModifiers.h"
#include "Collision.h"
#include "InputHistory.h"
#include "Rotation.h"
#include "ClientGraphicState.h"
#include "GraphicState.h"
#include "IsPlayerEntity.h"
#include "UserConfig.h"
#include "Camera.h"
#include "SDLHelpers.h"
#include "NeedsAdjacentChunks.h"
#include "Transforms.h"
#include "Config.h"
#include "Log.h"
#include "entt/signal/dispatcher.hpp"

namespace AM
{
namespace Client
{
ServerConnectionSystem::ServerConnectionSystem(
    const SimulationContext& inSimContext, std::atomic<Uint32>& inCurrentTick)
: world{inSimContext.simulation.getWorld()}
, network{inSimContext.network}
, graphicData{inSimContext.graphicData}
, simEventDispatcher{inSimContext.simEventDispatcher}
, currentTick{inCurrentTick}
, connectionRequestQueue{}
, connectionResponseQueue{inSimContext.networkEventDispatcher}
, connectionErrorQueue{inSimContext.networkEventDispatcher}
, logoutUpdateQueue{inSimContext.networkEventDispatcher}
, disconnectNoticeQueue{inSimContext.networkEventDispatcher}
, connectionState{ConnectionState::Disconnected}
, connectionAttemptTimer{}
{
    // Listen for UI connection requests.
    inSimContext.uiEventDispatcher.sink<ConnectionRequest>()
        .connect<&ServerConnectionSystem::onUIConnectionRequest>(*this);
}

void ServerConnectionSystem::processConnectionEvents()
{
    if (connectionState == ConnectionState::Disconnected) {
        // Check for a connection request from the UI.
        if (!(connectionRequestQueue.empty())) {
            ConnectionRequest& connectionRequest{
                connectionRequestQueue.front()};
            if (!Config::RUN_OFFLINE) {
                // Kick off a connection attempt with the server.
                network.worldEndpoint.connect(connectionRequest.ticket);
                connectionState = ConnectionState::AwaitingResponse;
                connectionAttemptTimer.reset();
            }
            connectionRequestQueue.pop();

            if (Config::RUN_OFFLINE) {
                // No need to connect if we're running offline. Just mock up
                // the local player data.
                initMockSimState();
                return;
            }
        }
    }
    else if (connectionState == ConnectionState::AwaitingResponse) {
        // Wait for a connection response from the server.
        ConnectionResponse connectionResponse;
        if (connectionResponseQueue.pop(connectionResponse)) {
            if (connectionResponse.result == ConnectionResponse::Success) {
                initSimState(connectionResponse);
                connectionState = ConnectionState::Connected;
                simEventDispatcher.trigger<SimulationStarted>();
            }
            else {
                LOG_WARN("Server rejected connection. Result: %u",
                         static_cast<unsigned int>(connectionResponse.result));
                ConnectionError::Type errorType{
                    (connectionResponse.result
                     == ConnectionResponse::InvalidTicket)
                        ? ConnectionError::Type::InvalidTicket
                        : ConnectionError::Type::Rejected};
                abortConnectionAttempt(errorType);
                return;
            }
        }
        // If we've timed out, send a failure signal.
        else if (connectionAttemptTimer.getTime()
                 >= CONNECTION_RESPONSE_WAIT_S) {
            abortConnectionAttempt(ConnectionError::Type::Failed);
            return;
        }
    }
    else if (connectionState == ConnectionState::Connected) {
        processLogoutUpdates();
        if (connectionState == ConnectionState::Disconnected) {
            return;
        }
    }

    // If the server told us why it's disconnecting us, disconnect and report
    // the reason.
    // Note: Logouts are reported through WorldLogoutUpdate instead (see
    //       processLogoutUpdates()).
    DisconnectNotice disconnectNotice{};
    if (disconnectNoticeQueue.pop(disconnectNotice)
        && (disconnectNotice.reason != DisconnectNotice::Logout)) {
        LOG_WARN("Server disconnected us. Reason: %u",
                 static_cast<unsigned int>(disconnectNotice.reason));
        disconnectFromServer(getConnectionErrorType(disconnectNotice.reason));
        return;
    }

    // If the connection is lost, reset all network and sim state.
    ConnectionError connectionError;
    if (connectionErrorQueue.pop(connectionError)) {
        disconnectFromServer(connectionError.type);
    }
}

ServerConnectionSystem::ConnectionState
    ServerConnectionSystem::getConnectionState()
{
    return connectionState;
}

void ServerConnectionSystem::abortConnectionAttempt(
    ConnectionError::Type errorType)
{
    // Spin down the endpoint so we can try again later.
    // Note: The server may have closed the socket after responding, which
    //       would have queued a redundant error. We report our own error
    //       instead.
    closeConnection();
    simEventDispatcher.trigger<ConnectionError>({errorType});
}

void ServerConnectionSystem::disconnectFromServer(
    ConnectionError::Type errorType)
{
    // Note: The server may have sent a notice and closed the socket, which
    //       would have queued redundant events. We report a single error.
    closeConnection();
    clearSimState();
    simEventDispatcher.trigger<ConnectionError>({errorType});
}

void ServerConnectionSystem::onUIConnectionRequest(
    ConnectionRequest& connectionRequest)
{
    // Note: Moving wipes the ticket from the given request.
    connectionRequestQueue.emplace(std::move(connectionRequest));
}

void ServerConnectionSystem::processLogoutUpdates()
{
    WorldLogoutUpdate logoutUpdate{};
    while (logoutUpdateQueue.pop(logoutUpdate)) {
        if (logoutUpdate.type == WorldLogoutUpdate::Completed) {
            // The server removed our entity. Disconnect and reset our state.
            // Note: The server follows this update with a DisconnectNotice
            //       and closes the socket, which may have queued redundant
            //       events. Since this was an intentional disconnect, they're
            //       discarded.
            closeConnection();
            clearSimState();
            LOG_INFO("Logged out.");

            simEventDispatcher.trigger(logoutUpdate);
            return;
        }

        // Started or Canceled. Pass it to the UI.
        simEventDispatcher.trigger(logoutUpdate);
    }
}

void ServerConnectionSystem::initSimState(
    ConnectionResponse& connectionResponse)
{
    LOG_INFO("Received connection response. ID: %u, tick: %u",
             connectionResponse.localPlayer.entity,
             connectionResponse.tickNum);

    // Resize the world's tile map.
    world.tileMap.setMapSize(connectionResponse.mapXLengthChunks,
                             connectionResponse.mapYLengthChunks,
                             connectionResponse.mapZLengthChunks);
    LOG_INFO("Setting map size to: (%u, %u, %u)ch.",
             connectionResponse.mapXLengthChunks,
             connectionResponse.mapYLengthChunks,
             connectionResponse.mapZLengthChunks);

    // Allocate the locator grids.
    world.entityLocator.setGridSize(world.tileMap.getTileExtent());
    world.collisionLocator.setGridSize(world.tileMap.getTileExtent());

    // Aim our tick for some reasonable point ahead of the server.
    // The server will adjust us after the first message anyway.
    currentTick = connectionResponse.tickNum + Config::INITIAL_TICK_OFFSET;

    // Save the local player's entity ID so we can treat it differently.
    world.localPlayerEntity = connectionResponse.localPlayer.entity;

    // Construct the local player.
    EntityInitHelpers::createEntity(world, graphicData,
                                    connectionResponse.localPlayer);
    EntityInitHelpers::finishLocalPlayer(world);
    LOG_INFO("Local player added: %u", world.localPlayerEntity);
}

void ServerConnectionSystem::initMockSimState()
{
    // Create the local player.
    entt::registry& registry{world.registry};
    entt::entity newEntity{registry.create()};

    // Save the local player's entity ID for convenience.
    world.localPlayerEntity = newEntity;

    // Set up the local player's sim components.
    // Note: Be careful with holding onto references here. If components
    //       are added to the same group, the ref will be invalidated.
    registry.emplace<IsPlayerEntity>(newEntity);
    registry.emplace<Name>(newEntity,
                           std::to_string(static_cast<Uint32>(newEntity)));
    registry.emplace<Inventory>(newEntity);

    registry.emplace<Input>(newEntity);
    registry.emplace<Position>(newEntity, 0.0f, 0.0f, 0.0f);
    world.entityLocator.updateEntity(newEntity, {0.0f, 0.0f, 0.0f});
    registry.emplace<PreviousPosition>(newEntity, 0.0f, 0.0f, 0.0f);
    registry.emplace<Movement>(newEntity);
    registry.emplace<MovementModifiers>(newEntity);
    registry.emplace<Rotation>(newEntity);
    registry.emplace<InputHistory>(newEntity);

    const EntityGraphicSet& graphicSet{graphicData.getEntityGraphicSet(
        SharedConfig::DEFAULT_ENTITY_GRAPHIC_SET)};
    registry.emplace<GraphicState>(newEntity, graphicSet.numericID);

    // Entity collision always comes from its Idle South graphic.
    const auto& graphicArr{graphicSet.graphics.at(EntityGraphicType::Idle)};
    const GraphicRef& graphic{graphicArr.at(Rotation::Direction::South)};
    const BoundingBox& modelBounds{graphic.getModelBounds()};
    const Collision& collision{registry.emplace<Collision>(
        newEntity, modelBounds,
        Transforms::modelToWorldEntity(modelBounds,
                                       registry.get<Position>(newEntity)))};
    const CollisionBitSets& collisionBitSets{
        registry.emplace<CollisionBitSets>(newEntity)};

    // Entities with Collision get added to the locator.
    world.collisionLocator.updateEntity(newEntity, collision.worldBounds,
                                        collisionBitSets.getCollisionLayers());

    // Entities with GraphicState also get a ClientGraphicState.
    registry.emplace<ClientGraphicState>(newEntity, EntityGraphicType::Idle,
                                         Rotation::Direction::South);

    // TODO: Switch to logical screen size and do scaling in Renderer.
    UserConfig& userConfig{UserConfig::get()};
    registry.emplace<Camera>(
        newEntity, Camera::CenterOnEntity, Position{}, PreviousPosition{},
        BoundingBox{}, SDLHelpers::rectToFRect(userConfig.getWindowSize()));
}

void ServerConnectionSystem::clearSimState()
{
    world.registry.clear();
    world.localPlayerEntity = entt::null;
    world.tileMap.clear();

    // The current tick needs to be set back to 0 so the Network knows to stop
    // sending heartbeats.
    currentTick = 0;
}

ConnectionError::Type ServerConnectionSystem::getConnectionErrorType(
    DisconnectNotice::Reason reason)
{
    switch (reason) {
        case DisconnectNotice::LoggedInElsewhere: {
            return ConnectionError::Type::LoggedInElsewhere;
        }
        case DisconnectNotice::Kicked: {
            return ConnectionError::Type::Kicked;
        }
        case DisconnectNotice::Banned: {
            return ConnectionError::Type::Banned;
        }
        case DisconnectNotice::ServerShutdown: {
            return ConnectionError::Type::ServerShutdown;
        }
        default: {
            return ConnectionError::Type::Disconnected;
        }
    }
}

void ServerConnectionSystem::closeConnection()
{
    // Note: disconnect() waits for the IO thread to close the connection, so
    //       nothing else will be pushed once it returns.
    network.worldEndpoint.disconnect();

    // Discard any events that were queued before the connection closed, so
    // they aren't processed in the next session.
    connectionResponseQueue.clear();
    connectionErrorQueue.clear();
    logoutUpdateQueue.clear();
    disconnectNoticeQueue.clear();

    connectionState = ConnectionState::Disconnected;

    // Tell the rest of the app to discard any messages from this session.
    simEventDispatcher.trigger<SimulationStopped>();
}

} // namespace Client
} // namespace AM
