#include "TileUpdateSystem.h"
#include "SimulationContext.h"
#include "Simulation.h"
#include "World.h"
#include "Network.h"
#include "GraphicData.h"
#include "ISimulationExtension.h"
#include "ClientSimData.h"
#include "ChunkPosition.h"
#include "TilePosition.h"
#include "TileLayer.h"
#include "Terrain.h"
#include "Wall.h"
#include "AMAssert.h"
#include "tracy/Tracy.hpp"
#include <variant>

namespace AM
{
namespace WorldServer
{
/** Returns the extent that's in range of a given tile update.
    Note: This matches ChunkUpdateSystem's behavior, which includes all
          directly surrounding chunks in the X/Y directions, and every chunk
          along the Z axis. */
struct InRangeExtentGetter {
    TileMap& tileMap;

    ChunkExtent operator()(const TileExtentClearLayers& tileUpdate)
    {
        const ChunkExtent& mapChunkExtent{tileMap.getChunkExtent()};
        ChunkExtent chunkExtent{tileUpdate.tileExtent};
        chunkExtent.x -= 1;
        chunkExtent.y -= 1;
        chunkExtent.z = mapChunkExtent.z;
        chunkExtent.xLength += 2;
        chunkExtent.yLength += 2;
        chunkExtent.zLength = mapChunkExtent.zLength;
        return chunkExtent.intersectWith(mapChunkExtent);
    }

    // TileAddLayer, TileRemoveLayer, TileClearLayers
    template<typename T>
    ChunkExtent operator()(const T& tileUpdate)
    {
        const ChunkExtent& mapChunkExtent{tileMap.getChunkExtent()};
        ChunkPosition centerChunk{tileUpdate.tilePosition};
        ChunkExtent chunkExtent{
            (centerChunk.x - 1),   (centerChunk.y - 1), mapChunkExtent.z, 3, 3,
            mapChunkExtent.zLength};
        return chunkExtent.intersectWith(tileMap.getChunkExtent());
    }
};

/** Sends the given tile update to the currently set client clientHandle. */
struct UpdateSender {
    Network& network;
    ConnectionHandle clientHandle{};

    template<typename T>
    void operator()(const T& tileUpdate)
    {
        network.clientEndpoint.send<T>(clientHandle, tileUpdate);
    }
};

TileUpdateSystem::TileUpdateSystem(const SimulationContext& inSimContext)
: world{inSimContext.simulation.getWorld()}
, network{inSimContext.network}
, graphicData{inSimContext.graphicData}
, extension{nullptr}
, addLayerRequestQueue{inSimContext.networkEventDispatcher}
, removeLayerRequestQueue{inSimContext.networkEventDispatcher}
, clearLayersRequestQueue{inSimContext.networkEventDispatcher}
, extentClearLayersRequestQueue{inSimContext.networkEventDispatcher}
{
}

void TileUpdateSystem::updateTiles()
{
    ZoneScoped;

    // Disable auto collision rebuild (it's more efficient to do it all after).
    world.tileMap.setAutoRebuildCollision(false);

    // Process any waiting update requests.
    TileAddLayer addLayerRequest{};
    while (addLayerRequestQueue.pop(addLayerRequest)) {
        addTileLayer(addLayerRequest);
    }

    TileRemoveLayer removeLayerRequest{};
    while (removeLayerRequestQueue.pop(removeLayerRequest)) {
        remTileLayer(removeLayerRequest);
    }

    TileClearLayers clearLayersRequest{};
    while (clearLayersRequestQueue.pop(clearLayersRequest)) {
        clearTileLayers(clearLayersRequest);
    }

    TileExtentClearLayers clearExtentLayersRequest{};
    while (extentClearLayersRequestQueue.pop(clearExtentLayersRequest)) {
        clearExtentLayers(clearExtentLayersRequest);
    }

    // Re-enable auto collision rebuild (rebuilds any dirty tiles).
    world.tileMap.setAutoRebuildCollision(true);
}

void TileUpdateSystem::sendTileUpdates()
{
    auto clientView = world.registry.view<ClientSimData>();
    const std::vector<TileMapBase::TileUpdateVariant>& tileUpdateHistory{
        world.tileMap.getTileUpdateHistory()};

    // For every tile update that occurred since we last sent updates.
    InRangeExtentGetter extentGetter{world.tileMap};
    UpdateSender updateSender{network};
    for (const auto& updateVariant : tileUpdateHistory) {
        // Find the entities that are in range of this update.
        ChunkExtent inRangeExtent{std::visit(extentGetter, updateVariant)};
        std::vector<entt::entity>& entitiesInRange{
            world.entityLocator.getEntities(inRangeExtent)};

        // Send the update to all of the in-range clients.
        for (entt::entity entity : entitiesInRange) {
            if (world.registry.all_of<ClientSimData>(entity)) {
                ClientSimData& client{clientView.get<ClientSimData>(entity)};
                updateSender.clientHandle = client.clientHandle;
                std::visit(updateSender, updateVariant);
            }
        }
    }

    world.tileMap.clearTileUpdateHistory();
}

void TileUpdateSystem::setExtension(ISimulationExtension* inExtension)
{
    extension = inExtension;
}

void TileUpdateSystem::addTileLayer(const TileAddLayer& addLayerRequest)
{
    // If the graphic value isn't valid for the layer type, skip this request.
    if (!isGraphicValueValid(addLayerRequest.layerType,
                             addLayerRequest.graphicValue)) {
        return;
    }
    // If the graphic set doesn't exist, skip this request.
    else if (!isGraphicSetValid(addLayerRequest.layerType,
                                addLayerRequest.graphicSetID)) {
        return;
    }
    // If the project says the tile isn't editable, skip this request.
    else if (!(extension->isTileExtentEditable(
                 addLayerRequest.clientHandle,
                 {addLayerRequest.tilePosition.x,
                  addLayerRequest.tilePosition.y,
                  addLayerRequest.tilePosition.z, 1, 1, 1}))) {
        return;
    }

    if (addLayerRequest.layerType == TileLayer::Type::Terrain) {
        world.tileMap.addTerrain(
            addLayerRequest.tilePosition, addLayerRequest.graphicSetID,
            static_cast<Terrain::Value>(addLayerRequest.graphicValue));
    }
    else if (addLayerRequest.layerType == TileLayer::Type::Floor) {
        world.tileMap.addFloor(
            addLayerRequest.tilePosition, addLayerRequest.tileOffset,
            addLayerRequest.graphicSetID,
            static_cast<Rotation::Direction>(addLayerRequest.graphicValue));
    }
    else if (addLayerRequest.layerType == TileLayer::Type::Wall) {
        world.tileMap.addWall(
            addLayerRequest.tilePosition, addLayerRequest.graphicSetID,
            static_cast<Wall::Type>(addLayerRequest.graphicValue));
    }
    else if (addLayerRequest.layerType == TileLayer::Type::Object) {
        world.tileMap.addObject(
            addLayerRequest.tilePosition, addLayerRequest.tileOffset,
            addLayerRequest.graphicSetID,
            static_cast<Rotation::Direction>(addLayerRequest.graphicValue));
    }
}

void TileUpdateSystem::remTileLayer(const TileRemoveLayer& remLayerRequest)
{
    // If the graphic value isn't valid for the layer type, skip this request.
    if (!isGraphicValueValid(remLayerRequest.layerType,
                             remLayerRequest.graphicValue)) {
        return;
    }
    // If the project says the tile isn't editable, skip this request.
    else if (!(extension->isTileExtentEditable(
                 remLayerRequest.clientHandle,
                 {remLayerRequest.tilePosition.x,
                  remLayerRequest.tilePosition.y,
                  remLayerRequest.tilePosition.z, 1, 1, 1}))) {
        return;
    }

    if (remLayerRequest.layerType == TileLayer::Type::Terrain) {
        world.tileMap.remTerrain(remLayerRequest.tilePosition);
    }
    else if (remLayerRequest.layerType == TileLayer::Type::Floor) {
        world.tileMap.remFloor(
            remLayerRequest.tilePosition, remLayerRequest.tileOffset,
            remLayerRequest.graphicSetID,
            static_cast<Rotation::Direction>(remLayerRequest.graphicValue));
    }
    else if (remLayerRequest.layerType == TileLayer::Type::Wall) {
        world.tileMap.remWall(
            remLayerRequest.tilePosition,
            static_cast<Wall::Type>(remLayerRequest.graphicValue));
    }
    else if (remLayerRequest.layerType == TileLayer::Type::Object) {
        world.tileMap.remObject(
            remLayerRequest.tilePosition, remLayerRequest.tileOffset,
            remLayerRequest.graphicSetID,
            static_cast<Rotation::Direction>(remLayerRequest.graphicValue));
    }
}

void TileUpdateSystem::clearTileLayers(
    const TileClearLayers& clearLayersRequest)
{
    // If the project says the tile isn't editable, skip this request.
    if (!(extension->isTileExtentEditable(clearLayersRequest.clientHandle,
                                          {clearLayersRequest.tilePosition.x,
                                           clearLayersRequest.tilePosition.y,
                                           clearLayersRequest.tilePosition.z, 1,
                                           1, 1}))) {
        return;
    }

    world.tileMap.clearTileLayers(clearLayersRequest.tilePosition,
                                  clearLayersRequest.layerTypesToClear);
}

void TileUpdateSystem::clearExtentLayers(
    const TileExtentClearLayers& clearExtentLayersRequest)
{
    // If the project says the extent isn't editable, skip this request.
    if (!(extension->isTileExtentEditable(
            clearExtentLayersRequest.clientHandle,
            clearExtentLayersRequest.tileExtent))) {
        return;
    }

    world.tileMap.clearExtentLayers(clearExtentLayersRequest.tileExtent,
                                    clearExtentLayersRequest.layerTypesToClear);
}

bool TileUpdateSystem::isGraphicValueValid(TileLayer::Type layerType,
                                           Uint8 graphicValue) const
{
    // Note: Gap fill walls are valid in the map, but they can't be requested.
    //       The tile map adds and removes them automatically.
    if (layerType == TileLayer::Type::Wall) {
        return (graphicValue == Wall::Type::North)
               || (graphicValue == Wall::Type::West);
    }

    return TileLayer::isGraphicValueValid(layerType, graphicValue);
}

bool TileUpdateSystem::isGraphicSetValid(TileLayer::Type layerType,
                                         Uint16 graphicSetID) const
{
    switch (layerType) {
        case TileLayer::Type::Terrain: {
            return graphicData.findTerrainGraphicSet(graphicSetID) != nullptr;
        }
        case TileLayer::Type::Floor: {
            return graphicData.findFloorGraphicSet(graphicSetID) != nullptr;
        }
        case TileLayer::Type::Wall: {
            return graphicData.findWallGraphicSet(graphicSetID) != nullptr;
        }
        case TileLayer::Type::Object: {
            return graphicData.findObjectGraphicSet(graphicSetID) != nullptr;
        }
        default: {
            // Invalid layer type.
            return false;
        }
    }
}

} // End namespace WorldServer
} // End namespace AM
