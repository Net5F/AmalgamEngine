#include "ItemSystem.h"
#include "SimulationContext.h"
#include "Simulation.h"
#include "Network.h"
#include "ItemData.h"
#include "IconData.h"
#include "Database.h"
#include "EntityItemHandlerLua.h"
#include "ISimulationExtension.h"
#include "ClientSimData.h"
#include "Inventory.h"
#include "Castable.h"
#include "ItemHandler.h"
#include "ItemUpdate.h"
#include "ItemError.h"
#include "CombineItems.h"
#include "StringHelpers.h"
#include "SystemMessage.h"
#include "Log.h"
#include "sol/sol.hpp"
#include <algorithm>

namespace AM
{
namespace WorldServer
{
ItemSystem::ItemSystem(const SimulationContext& inSimContext)
: world{inSimContext.simulation.getWorld()}
, network{inSimContext.network}
, itemData{inSimContext.itemData}
, iconData{inSimContext.iconData}
, entityItemHandlerLua{inSimContext.simulation.getEntityItemHandlerLua()}
, extension{nullptr}
, updatedItems{}
, itemInitRequestQueue{inSimContext.networkEventDispatcher}
, itemChangeRequestQueue{inSimContext.networkEventDispatcher}
, combineItemsRequestQueue{inSimContext.networkEventDispatcher}
, useItemOnEntityRequestQueue{inSimContext.networkEventDispatcher}
, itemDataRequestQueue{inSimContext.networkEventDispatcher}
{
    // When an item is updated, add it to updatedItems.
    itemData.itemUpdated.connect<&ItemSystem::itemUpdated>(this);

    // Register a callback for item Examine interactions.
    world.castHelper.setOnItemInteractionCompleted(
        ItemInteractionType::Examine,
        [this](const CastInfo& castInfo) { examineItem(castInfo); });
}

void ItemSystem::processUseItemInteractions()
{
    // Process any waiting messages.
    CombineItemsRequest combineItemsRequest{};
    while (combineItemsRequestQueue.pop(combineItemsRequest)) {
        combineItems(combineItemsRequest.sourceSlotIndex,
                     combineItemsRequest.targetSlotIndex,
                     combineItemsRequest.clientHandle);
    }

    UseItemOnEntityRequest useItemOnEntityRequest{};
    while (useItemOnEntityRequestQueue.pop(useItemOnEntityRequest)) {
        useItemOnEntity(useItemOnEntityRequest.sourceSlotIndex,
                        useItemOnEntityRequest.targetEntity,
                        useItemOnEntityRequest.clientHandle);
    }
}

void ItemSystem::processItemUpdates()
{
    // Process any waiting requests to create or change items.
    ItemInitRequest itemInitRequest{};
    while (itemInitRequestQueue.pop(itemInitRequest)) {
        handleInitRequest(itemInitRequest);
    }
    ItemChangeRequest itemChangeRequest{};
    while (itemChangeRequestQueue.pop(itemChangeRequest)) {
        handleChangeRequest(itemChangeRequest);
    }

    // If any items definitions were changed, send the new definitions to all
    // players that own that item.
    if (updatedItems.size() > 0) {
        // Remove duplicates from the vector.
        std::sort(updatedItems.begin(), updatedItems.end());
        updatedItems.erase(
            std::unique(updatedItems.begin(), updatedItems.end()),
            updatedItems.end());

        // TODO: Instead of iterating each inventory slot, find a way to
        //       sort and efficiently search for matches.
        // If any player's inventory contains an updated item, send the new
        // definition.
        auto view{world.registry.view<ClientSimData, Inventory>()};
        for (auto [entity, client, inventory] : view.each()) {
            for (const Inventory::ItemSlot& itemSlot : inventory.slots) {
                auto it{std::find(updatedItems.begin(), updatedItems.end(),
                                  itemSlot.ID)};
                if (it != updatedItems.end()) {
                    const Item& item{*(itemData.findItem(itemSlot.ID))};
                    network.clientEndpoint.send(
                        client.clientHandle,
                        ItemUpdate{item.displayName, item.stringID,
                                   item.numericID, item.iconID,
                                   item.maxStackSize,
                                   item.supportedInteractions,
                                   itemData.getItemVersion(item.numericID)});
                }
            }
        }

        updatedItems.clear();
    }

    // Send item definitions to any requestors.
    ItemDataRequest itemDataRequest{};
    while (itemDataRequestQueue.pop(itemDataRequest)) {
        handleDataRequest(itemDataRequest);
    }
}

void ItemSystem::setExtension(ISimulationExtension* inExtension)
{
    extension = inExtension;
}

void ItemSystem::itemUpdated(ItemID itemID)
{
    updatedItems.emplace_back(itemID);
}

void ItemSystem::examineItem(const CastInfo& castInfo)
{
    // Send the item's description.
    // Note: Since all items have a description, you could imagine sending it
    //       with the initial ItemUpdate. To save data, we send it when
    //       requested instead (we assume that people are rarely going to
    //       examine items, compared to how often we send ItemUpdates).
    network.clientEndpoint.send(castInfo.clientHandle,
                                SystemMessage{castInfo.item->description});
}

void ItemSystem::combineItems(Uint8 sourceSlotIndex, Uint8 targetSlotIndex,
                              ConnectionHandle clientHandle)
{
    // Find the client's player entity ID.
    entt::entity playerEntity{world.getPlayerEntity(clientHandle)};
    if (playerEntity != entt::null) {
        // If the combination is successful, tell the client.
        auto& inventory{world.registry.get<Inventory>(playerEntity)};
        const ItemCombination* combination{
            inventory.combineItems(sourceSlotIndex, targetSlotIndex, itemData)};
        if (combination) {
            ItemID resultItemID{combination->resultItemID};
            const Item* item{itemData.findItem(resultItemID)};
            ItemVersion resultItemVersion{
                itemData.getItemVersion(resultItemID)};
            network.clientEndpoint.send(
                clientHandle,
                CombineItems{sourceSlotIndex, targetSlotIndex, resultItemID,
                             item->maxStackSize, resultItemVersion});
            network.clientEndpoint.send(
                clientHandle, SystemMessage{combination->description});
        }
        else {
            // No combination for the item. Give the user feedback.
            network.clientEndpoint.send(clientHandle,
                                        SystemMessage{"Nothing happens."});
        }
    }
}

void ItemSystem::useItemOnEntity(Uint8 sourceSlotIndex,
                                 entt::entity targetEntity,
                                 ConnectionHandle clientHandle)
{
    // Find the client's player entity ID.
    entt::entity playerEntity{world.getPlayerEntity(clientHandle)};
    if (playerEntity != entt::null) {
        // If the slot is invalid or empty, do nothing.
        Inventory& inventory{world.registry.get<Inventory>(playerEntity)};
        ItemID sourceItemID{inventory.slots[sourceSlotIndex].ID};
        if (!sourceItemID) {
            return;
        }

        // Note: We assume the item exists since it's present in an inventory.
        const Item* item{itemData.findItem(sourceItemID)};

        // If the entity has a non-empty handler, run it.
        if (const ItemHandler* itemHandler{
                world.registry.try_get<ItemHandler>(targetEntity)};
            itemHandler && !(itemHandler->handlerScript.script.empty())) {
            runEntityItemHandlerScript(clientHandle, playerEntity, targetEntity,
                                       item, itemHandler->handlerScript);
        }
        else {
            // No handler for the item. Give the user feedback.
            network.clientEndpoint.send(clientHandle,
                                        SystemMessage{"Nothing happens."});
        }
    }
}

void ItemSystem::handleInitRequest(const ItemInitRequest& itemInitRequest)
{
    // Check that a string ID was provided.
    ItemError::Type errorType{ItemError::NotSet};
    if (itemInitRequest.stringID == "") {
        errorType = ItemError::StringIDMissing;
    }
    // Check that the string ID isn't taken by another item.
    else if (itemData.findItem(itemInitRequest.stringID)) {
        errorType = ItemError::StringIDInUse;
    }
    // Check that the icon exists.
    else if (!isIconIDValid(itemInitRequest.iconID)) {
        errorType = ItemError::IconIDNotFound;
    }
    // Check that the project says the request is valid.
    else if (!(extension->isItemInitRequestValid(itemInitRequest))) {
        errorType = ItemError::PermissionFailure;
    }

    // If we found an error, send it to the requesting client.
    if (errorType != ItemError::NotSet) {
        network.clientEndpoint.send(itemInitRequest.clientHandle,
                                    ItemError{itemInitRequest.displayName,
                                              itemInitRequest.stringID,
                                              NULL_ITEM_ID, errorType});
        return;
    }

    // Build the new item.
    Item item{};
    item.displayName = itemInitRequest.displayName;
    item.stringID = itemInitRequest.stringID;
    item.iconID = itemInitRequest.iconID;

    // Run the init script. If there was an error, return early.
    if (!(runItemInitScript(itemInitRequest.clientHandle,
                            itemInitRequest.initScript, item))) {
        return;
    }

    // Create the item (should always succeed since we checked the string ID).
    const Item* newItem{
        itemData.createItem(item, itemInitRequest.initScript.script)};
    AM_ASSERT(newItem != nullptr, "Failed to create item.");

    // Send the requester the new item's definition.
    network.clientEndpoint.send(
        itemInitRequest.clientHandle,
        ItemUpdate{newItem->displayName, newItem->stringID, newItem->numericID,
                   newItem->iconID, newItem->maxStackSize,
                   newItem->supportedInteractions,
                   itemData.getItemVersion(newItem->numericID)});
}

void ItemSystem::handleChangeRequest(const ItemChangeRequest& itemChangeRequest)
{
    // Check that the numeric ID exists.
    ItemError::Type errorType{ItemError::NotSet};
    if (!(itemData.findItem(itemChangeRequest.itemID))) {
        errorType = ItemError::NumericIDNotFound;
    }
    // Check that a string ID was provided.
    else if (itemChangeRequest.stringID == "") {
        errorType = ItemError::StringIDMissing;
    }
    // Check that the string ID isn't taken by another item.
    else if (const Item* item{itemData.findItem(itemChangeRequest.stringID)};
             item && (item->numericID != itemChangeRequest.itemID)) {
        errorType = ItemError::StringIDInUse;
    }
    // Check that the icon exists.
    else if (!isIconIDValid(itemChangeRequest.iconID)) {
        errorType = ItemError::IconIDNotFound;
    }
    // Check that the project says the request is valid.
    else if (!(extension->isItemChangeRequestValid(itemChangeRequest))) {
        errorType = ItemError::PermissionFailure;
    }

    // If we found an error, send it to the requesting client.
    if (errorType != ItemError::NotSet) {
        network.clientEndpoint.send(
            itemChangeRequest.clientHandle,
            ItemError{itemChangeRequest.displayName, itemChangeRequest.stringID,
                      itemChangeRequest.itemID, errorType});
        return;
    }

    // Build the updated item.
    Item item{};
    item.displayName = itemChangeRequest.displayName;
    item.stringID = itemChangeRequest.stringID;
    item.numericID = itemChangeRequest.itemID;
    item.iconID = itemChangeRequest.iconID;

    // Run the init script. If there was an error, return early.
    if (!(runItemInitScript(itemChangeRequest.clientHandle,
                            itemChangeRequest.initScript, item))) {
        return;
    }

    // Update the item (should always succeed since we checked the ID).
    const Item* updatedItem{
        itemData.updateItem(item, itemChangeRequest.initScript.script)};
    AM_ASSERT(updatedItem != nullptr, "Failed to update item.");

    // Send the requester the new item's definition.
    // Note: If the requester owns the item, we'll end up double-sending
    //       them this update, which isn't a big deal.
    network.clientEndpoint.send(
        itemChangeRequest.clientHandle,
        ItemUpdate{updatedItem->displayName, updatedItem->stringID,
                   updatedItem->numericID, updatedItem->iconID,
                   updatedItem->maxStackSize,
                   updatedItem->supportedInteractions,
                   itemData.getItemVersion(updatedItem->numericID)});
}

void ItemSystem::handleDataRequest(const ItemDataRequest& itemDataRequest)
{
    // If the item exists, send an update.
    bool itemWasFound{false};
    std::visit(
        [&](auto& itemID) {
            if (const Item* item{itemData.findItem(itemID)}) {
                itemWasFound = true;
                network.clientEndpoint.send(
                    itemDataRequest.clientHandle,
                    ItemUpdate{item->displayName, item->stringID,
                               item->numericID, item->iconID,
                               item->maxStackSize, item->supportedInteractions,
                               itemData.getItemVersion(item->numericID)});
            }
        },
        itemDataRequest.itemID);

    // If the requested item doesn't exist, send an error to the client.
    if (!itemWasFound) {
        ItemID numericID{};
        std::string stringID{};
        std::visit(
            [&](auto& itemID) {
                using T = std::decay_t<decltype(itemID)>;
                if constexpr (std::is_same_v<T, ItemID>) {
                    numericID = itemID;
                }
                else if constexpr (std::is_same_v<T, std::string>) {
                    stringID = itemID;
                }
            },
            itemDataRequest.itemID);
        network.clientEndpoint.send(
            itemDataRequest.clientHandle,
            ItemError{"", stringID, numericID, ItemError::StringIDNotFound});
    }
}

bool ItemSystem::isIconIDValid(IconID iconID) const
{
    return (iconID == NULL_ICON_ID) || (iconData.findIcon(iconID) != nullptr);
}

bool ItemSystem::runItemInitScript(ConnectionHandle clientHandle,
                                   const ItemInitScript& initScript, Item& item)
{
    // Run the given init script.
    std::string resultString{world.runItemInitScript(item, initScript.script)};

    // If there was an error while running the script, tell the user and return
    // false.
    if (!(resultString.empty())) {
        network.clientEndpoint.send(
            clientHandle, ItemError{item.displayName, "", item.numericID,
                                    ItemError::InitScriptFailure});
        network.clientEndpoint.send(clientHandle, SystemMessage{resultString});
        return false;
    }

    return true;
}

void ItemSystem::runEntityItemHandlerScript(
    ConnectionHandle clientHandle, entt::entity playerEntity,
    entt::entity targetEntity, const Item* item,
    const EntityItemHandlerScript& itemHandlerScript)
{
    // Run the given handler script.
    entityItemHandlerLua.clientHandle = clientHandle;
    entityItemHandlerLua.selfEntity = targetEntity;
    entityItemHandlerLua.targetEntity = playerEntity;
    entityItemHandlerLua.item = item;
    entityItemHandlerLua.luaState["self"] = targetEntity;
    entityItemHandlerLua.luaState["target"] = playerEntity;
    entityItemHandlerLua.luaState["itemID"] = item->stringID;
    auto result{entityItemHandlerLua.luaState.script(
        itemHandlerScript.script, &sol::script_pass_on_error)};

    // If there was an error while running the handler script, tell the
    // user.
    if (!(result.valid())) {
        sol::error err = result;
        network.clientEndpoint.send(clientHandle, SystemMessage{err.what()});
    }
}

} // namespace WorldServer
} // namespace AM
