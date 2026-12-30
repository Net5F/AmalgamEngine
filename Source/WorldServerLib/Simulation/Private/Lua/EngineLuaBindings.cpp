#include "EngineLuaBindings.h"
#include "EntityInitLua.h"
#include "EntityItemHandlerLua.h"
#include "ItemInitLua.h"
#include "DialogueLua.h"
#include "DialogueChoiceConditionLua.h"
#include "GraphicData.h"
#include "ItemData.h"
#include "Name.h"
#include "Position.h"
#include "GraphicState.h"
#include "BoundingBox.h"
#include "Transforms.h"
#include "CollisionBitSets.h"
#include "World.h"
#include "Network.h"
#include "Interaction.h"
#include "ItemHandler.h"
#include "Inventory.h"
#include "StoredValues.h"
#include "StableID.h"
#include "SystemMessage.h"
#include "DialogueResponse.h"
#include "StringHelpers.h"
#include "ItemProperty.h"
#include "sol/sol.hpp"
#include <time.h>

namespace AM
{
namespace WorldServer
{

EngineLuaBindings::EngineLuaBindings(
    EntityInitLua& inEntityInitLua,
    EntityItemHandlerLua& inEntityItemHandlerLua, ItemInitLua& inItemInitLua,
    DialogueLua& inDialogueLua,
    DialogueChoiceConditionLua& inDialogueChoiceConditionLua,
    const GraphicData& inGraphicData, const ItemData& inItemData,
    World& inWorld, Network& inNetwork)
: entityInitLua{inEntityInitLua}
, entityItemHandlerLua{inEntityItemHandlerLua}
, itemInitLua{inItemInitLua}
, dialogueLua{inDialogueLua}
, dialogueChoiceConditionLua{inDialogueChoiceConditionLua}
, graphicData{inGraphicData}
, itemData{inItemData}
, world{inWorld}
, network{inNetwork}
, dialogueChoiceLua{std::make_unique<sol::state>()}
, currentDialogueTopic{nullptr}
, workString{}
, workStringID{}
{
    // Initialize the Lua environments.
    // Note: We only allow the base library, to avoid giving scripts unsafe
    //       access to our system.
    entityInitLua.luaState.open_libraries(sol::lib::base);
    entityItemHandlerLua.luaState.open_libraries(sol::lib::base);
    itemInitLua.luaState.open_libraries(sol::lib::base);
    dialogueLua.luaState.open_libraries(sol::lib::base);
    dialogueChoiceConditionLua.luaState.open_libraries(sol::lib::base);

    // Add the GLOBAL Lua constant to the non-init environments.
    // Note: GLOBAL can be used instead of an entity ID when setting stored
    //       values.
    entityItemHandlerLua.luaState["GLOBAL"] = GlobalStore{};
    dialogueLua.luaState["GLOBAL"] = GlobalStore{};
    dialogueChoiceConditionLua.luaState["GLOBAL"] = GlobalStore{};

    // Add our bindings.
    addEntityInitBindings();
    addEntityItemHandlerBindings();
    addItemInitBindings();
    addDialogueBindings();
    addDialogueChoiceConditionBindings();
    addDialogueChoiceBindings();
}

void EngineLuaBindings::addEntityInitBindings()
{
    entityInitLua.luaState.set_function("setName", &EngineLuaBindings::setName,
                                        this);
    entityInitLua.luaState.set_function(
        "setGraphicSet", &EngineLuaBindings::setGraphicSet, this);
    entityInitLua.luaState.set_function(
        "setCollisionLayers", &EngineLuaBindings::setCollisionLayers, this);
    entityInitLua.luaState.set_function(
        "setCollisionMask", &EngineLuaBindings::setCollisionMask, this);
    // Note: TerrainWall, PlayerEntity, NonPlayerEntity are handled
    //       automatically.
    //       Object is only useful in setCollisionMask
    entityInitLua.luaState["CLT_OBJECT"] = CollisionLayerType::Object;
    entityInitLua.luaState["CLT_BLOCK_COLLISION"]
        = CollisionLayerType::BlockCollision;
    entityInitLua.luaState["CLT_BLOCK_LOS"] = CollisionLayerType::BlockLoS;

    entityInitLua.luaState.set_function(
        "addTalkInteraction", &EngineLuaBindings::addTalkInteraction, this);
    entityInitLua.luaState.set_function(
        "setItemHandler", &EngineLuaBindings::setItemHandler, this);
    entityInitLua.luaState.set_function("topic", &EngineLuaBindings::topic,
                                        this);
    entityInitLua.luaState.set_function("setStableID",
                                        &EngineLuaBindings::setStableID, this);
}

void EngineLuaBindings::addEntityItemHandlerBindings()
{
    entityItemHandlerLua.luaState.set_function(
        "addItem",
        [&](entt::entity entityToAddTo, std::string_view itemID, Uint8 count) {
            return addItem(entityToAddTo, itemID, count);
        });
    entityItemHandlerLua.luaState.set_function(
        "removeItem", [&](entt::entity entityToRemoveFrom,
                          std::string_view itemID, Uint8 count) {
            return removeItem(entityToRemoveFrom, itemID, count);
        });
    entityItemHandlerLua.luaState.set_function(
        "getItemCount",
        [&](entt::entity entityToCount, std::string_view itemID) {
            return getItemCount(entityToCount, itemID);
        });
    entityItemHandlerLua.luaState.set_function(
        "getEntityByStableID", &EngineLuaBindings::getEntityByStableID, this);
    entityItemHandlerLua.luaState.set_function(
        "storeUint", &EngineLuaBindings::storeUint, this);
    entityItemHandlerLua.luaState.set_function(
        "storeBool", &EngineLuaBindings::storeBool, this);
    entityItemHandlerLua.luaState.set_function(
        "storeInt", &EngineLuaBindings::storeInt, this);
    entityItemHandlerLua.luaState.set_function(
        "storeFloat", &EngineLuaBindings::storeFloat, this);
    entityItemHandlerLua.luaState.set_function(
        "storeTime", &EngineLuaBindings::storeTime, this);
    entityItemHandlerLua.luaState.set_function(
        "storeBitSet", &EngineLuaBindings::storeBitSet, this);
    entityItemHandlerLua.luaState.set_function(
        "storeBit", &EngineLuaBindings::storeBit, this);
    entityItemHandlerLua.luaState.set_function(
        "getStoredUint", &EngineLuaBindings::getStoredUint, this);
    entityItemHandlerLua.luaState.set_function(
        "getStoredBool", &EngineLuaBindings::getStoredBool, this);
    entityItemHandlerLua.luaState.set_function(
        "getStoredInt", &EngineLuaBindings::getStoredInt, this);
    entityItemHandlerLua.luaState.set_function(
        "getStoredFloat", &EngineLuaBindings::getStoredFloat, this);
    entityItemHandlerLua.luaState.set_function(
        "getStoredTime", &EngineLuaBindings::getStoredTime, this);
    entityItemHandlerLua.luaState.set_function(
        "getStoredBitSet", &EngineLuaBindings::getStoredBitSet, this);
    entityItemHandlerLua.luaState.set_function(
        "getStoredBit", &EngineLuaBindings::getStoredBit, this);
    entityItemHandlerLua.luaState.set_function(
        "getBit", &EngineLuaBindings::getBit, this);
    entityItemHandlerLua.luaState.set_function(
        "setBit", &EngineLuaBindings::setBit, this);
    entityItemHandlerLua.luaState.set_function(
        "getCurrentTime", &EngineLuaBindings::getCurrentTime, this);
    entityItemHandlerLua.luaState.set_function(
        "sendSystemMessage", [&](std::string_view message) {
            sendSystemMessage(message, entityItemHandlerLua.clientHandle);
        });
}

void EngineLuaBindings::addItemInitBindings()
{
    itemInitLua.luaState.set_function("setDescription",
                                      &EngineLuaBindings::setDescription, this);
    itemInitLua.luaState.set_function(
        "setMaxStackSize", &EngineLuaBindings::setMaxStackSize, this);
    itemInitLua.luaState.set_function("addCombination",
                                      &EngineLuaBindings::addCombination, this);
}

void EngineLuaBindings::addDialogueBindings()
{
    dialogueLua.luaState.set_function("say", &EngineLuaBindings::say, this);
    dialogueLua.luaState.set_function("narrate", &EngineLuaBindings::narrate,
                                      this);
    dialogueLua.luaState.set_function("setNextTopic",
                                      &EngineLuaBindings::setNextTopic, this);
    dialogueLua.luaState.set_function(
        "addItem",
        [&](entt::entity entityToAddTo, std::string_view itemID, Uint8 count) {
            return addItem(entityToAddTo, itemID, count);
        });
    dialogueLua.luaState.set_function(
        "removeItem", [&](entt::entity entityToRemoveFrom,
                          std::string_view itemID, Uint8 count) {
            return removeItem(entityToRemoveFrom, itemID, count);
        });
    dialogueLua.luaState.set_function(
        "getItemCount",
        [&](entt::entity entityToCount, std::string_view itemID) {
            return getItemCount(entityToCount, itemID);
        });
    dialogueLua.luaState.set_function(
        "getEntityByStableID", &EngineLuaBindings::getEntityByStableID, this);
    dialogueLua.luaState.set_function("storeUint",
                                      &EngineLuaBindings::storeUint, this);
    dialogueLua.luaState.set_function("storeBool",
                                      &EngineLuaBindings::storeBool, this);
    dialogueLua.luaState.set_function("storeInt", &EngineLuaBindings::storeInt,
                                      this);
    dialogueLua.luaState.set_function("storeFloat",
                                      &EngineLuaBindings::storeFloat, this);
    dialogueLua.luaState.set_function("storeTime",
                                      &EngineLuaBindings::storeTime, this);
    dialogueLua.luaState.set_function("storeBitSet",
                                      &EngineLuaBindings::storeBitSet, this);
    dialogueLua.luaState.set_function("storeBit", &EngineLuaBindings::storeBit,
                                      this);
    dialogueLua.luaState.set_function("getStoredUint",
                                      &EngineLuaBindings::getStoredUint, this);
    dialogueLua.luaState.set_function("getStoredBool",
                                      &EngineLuaBindings::getStoredBool, this);
    dialogueLua.luaState.set_function("getStoredInt",
                                      &EngineLuaBindings::getStoredInt, this);
    dialogueLua.luaState.set_function("getStoredFloat",
                                      &EngineLuaBindings::getStoredFloat, this);
    dialogueLua.luaState.set_function("getStoredTime",
                                      &EngineLuaBindings::getStoredTime, this);
    dialogueLua.luaState.set_function(
        "getStoredBitSet", &EngineLuaBindings::getStoredBitSet, this);
    dialogueLua.luaState.set_function("getStoredBit",
                                      &EngineLuaBindings::getStoredBit, this);
    dialogueLua.luaState.set_function("getBit", &EngineLuaBindings::getBit,
                                      this);
    dialogueLua.luaState.set_function("setBit", &EngineLuaBindings::setBit,
                                      this);
    dialogueLua.luaState.set_function("getCurrentTime",
                                      &EngineLuaBindings::getCurrentTime, this);
    dialogueLua.luaState.set_function(
        "sendSystemMessage", [&](std::string_view message) {
            sendSystemMessage(message, dialogueLua.clientHandle);
        });
}

void EngineLuaBindings::addDialogueChoiceConditionBindings()
{
    dialogueChoiceConditionLua.luaState.set_function(
        "getItemCount",
        [&](entt::entity entityToCount, std::string_view itemID) {
            return getItemCount(entityToCount, itemID);
        });
    dialogueChoiceConditionLua.luaState.set_function(
        "getEntityByStableID", &EngineLuaBindings::getEntityByStableID, this);
    dialogueChoiceConditionLua.luaState.set_function(
        "getStoredUint", &EngineLuaBindings::getStoredUint, this);
    dialogueChoiceConditionLua.luaState.set_function(
        "getStoredBool", &EngineLuaBindings::getStoredBool, this);
    dialogueChoiceConditionLua.luaState.set_function(
        "getStoredInt", &EngineLuaBindings::getStoredInt, this);
    dialogueChoiceConditionLua.luaState.set_function(
        "getStoredFloat", &EngineLuaBindings::getStoredFloat, this);
    dialogueChoiceConditionLua.luaState.set_function(
        "getStoredTime", &EngineLuaBindings::getStoredTime, this);
    dialogueChoiceConditionLua.luaState.set_function(
        "getStoredBitSet", &EngineLuaBindings::getStoredBitSet, this);
    dialogueChoiceConditionLua.luaState.set_function(
        "getStoredBit", &EngineLuaBindings::getStoredBit, this);
    dialogueChoiceConditionLua.luaState.set_function(
        "getCurrentTime", &EngineLuaBindings::getCurrentTime, this);
}

void EngineLuaBindings::addDialogueChoiceBindings()
{
    dialogueChoiceLua->set_function("choice", &EngineLuaBindings::choice, this);
    dialogueChoiceLua->set_function("choiceIf", &EngineLuaBindings::choiceIf,
                                    this);
}

void EngineLuaBindings::setName(std::string_view name)
{
    if (name.empty() || (name.size() > Name::MAX_LENGTH)) {
        // Note: We don't include the name, since it may be too long to send.
        throw std::runtime_error{
            "Failed to set name: Name must be between 1 and "
            + std::to_string(Name::MAX_LENGTH) + " characters."};
    }

    world.registry.emplace_or_replace<Name>(entityInitLua.selfEntity,
                                            std::string{name});
}

void EngineLuaBindings::setGraphicSet(std::string_view graphicSetID)
{
    entt::entity selfEntity{entityInitLua.selfEntity};
    if (!(world.registry.all_of<GraphicState>(selfEntity))) {
        throw std::runtime_error{"Failed to set graphic set: Entity does not "
                                 "have graphics components."};
    }

    // Try to find the requested graphic set.
    const EntityGraphicSet* graphicSet{
        graphicData.findEntityGraphicSet(graphicSetID)};
    if (!graphicSet) {
        workString.clear();
        workString.append("Failed to set graphic set: \"");
        workString.append(graphicSetID);
        workString.append("\" not found.");
        throw std::runtime_error{workString};
    }

    // If the new collision would be outside of the tile map, fail.
    const Position& position{world.registry.get<Position>(selfEntity)};
    BoundingBox worldBounds{Transforms::modelToWorldEntity(
        graphicSet->getCollisionModelBounds(), position)};
    if (!(world.tileMap.getTileExtent().contains(worldBounds))) {
        workString.clear();
        workString.append("Failed to set graphic set \"");
        workString.append(graphicSetID);
        workString.append("\": Entity's collision would be outside of the "
                          "tile map.");
        throw std::runtime_error{workString};
    }

    // Note: ComponentChangeSystem will update the entity's collision to match.
    world.registry.replace<GraphicState>(selfEntity, graphicSet->numericID);
}

void EngineLuaBindings::setCollisionLayers(CollisionLayerBitSet collisionLayers)
{
    entt::entity selfEntity{entityInitLua.selfEntity};
    if (world.registry.all_of<CollisionBitSets>(selfEntity)) {
        world.registry.patch<CollisionBitSets>(
            selfEntity, [&](CollisionBitSets& collisionBitSets) {
                collisionBitSets.setCollisionLayers(collisionLayers, selfEntity,
                                                    world.registry);
            });
    }
    else {
        throw std::runtime_error{"Failed to set collision mask: Entity does "
                                 "not have graphics components."};
    }
}

void EngineLuaBindings::setCollisionMask(CollisionLayerBitSet collisionMask)
{
    entt::entity selfEntity{entityInitLua.selfEntity};
    if (world.registry.all_of<CollisionBitSets>(selfEntity)) {
        world.registry.patch<CollisionBitSets>(
            selfEntity, [&](CollisionBitSets& collisionBitSets) {
                collisionBitSets.setCollisionMask(collisionMask);
            });
    }
    else {
        throw std::runtime_error{"Failed to set collision mask: Entity does "
                                 "not have graphics components."};
    }
}

void EngineLuaBindings::addTalkInteraction()
{
    Interaction& interaction{
        world.registry.get_or_emplace<Interaction>(entityInitLua.selfEntity)};
    if (!(interaction.add(EntityInteractionType::Talk))) {
        throw std::runtime_error{"Failed to add Talk interaction: Already "
                                 "present or interaction limit reached."};
    }
}

void EngineLuaBindings::setItemHandler(std::string_view handlerScript)
{
    checkMax("Failed to set item handler: Script length", handlerScript.size(),
             EntityItemHandlerScript::MAX_LENGTH);

    // Set the handler.
    entt::entity entity{entityInitLua.selfEntity};
    ItemHandler& itemHandler{
        world.registry.get_or_emplace<ItemHandler>(entity)};
    itemHandler.handlerScript.script = handlerScript;
}

void EngineLuaBindings::topic(std::string_view topicName,
                              std::string_view topicScript,
                              std::string_view choiceScript)
{
    // Note: We check these before adding the Dialogue component, since it
    //       should always have at least 1 topic.
    checkMax("Failed to add topic: Name length", topicName.size(),
             Dialogue::MAX_TOPIC_NAME_LENGTH);
    std::string errorPrefix{"Failed to add topic \"" + std::string{topicName}
                            + "\": "};
    checkMax(errorPrefix + "Topic script length", topicScript.size(),
             Dialogue::MAX_TOPIC_SCRIPT_LENGTH);

    entt::entity entity{entityInitLua.selfEntity};
    Dialogue& dialogue{world.registry.get_or_emplace<Dialogue>(entity)};
    checkMax(errorPrefix + "Topic count", dialogue.topics.size() + 1,
             Dialogue::MAX_TOPICS);

    // Add the new topic to the vector and the map.
    Dialogue::Topic& topic{dialogue.topics.emplace_back(
        std::string{topicName}, std::string{topicScript})};
    Uint8 topicIndex{static_cast<Uint8>(dialogue.topics.size() - 1)};
    dialogue.topicIndices.emplace(topicName, topicIndex);

    // Run the given choice script to fill the choices vector.
    currentDialogueTopic = &topic;
    auto result{
        dialogueChoiceLua->script(choiceScript, &sol::script_pass_on_error)};

    if (!(result.valid())) {
        sol::error err = result;
        workString.clear();
        workString.append("Error in choice script of topic \"");
        workString.append(topicName);
        workString.append("\": ");
        workString.append(err.what());
        throw std::runtime_error{workString};
    }
}

void EngineLuaBindings::setStableID(std::string_view stableID)
{
    if (!(world.setStableID(entityInitLua.selfEntity, stableID))) {
        workString.clear();
        workString.append("Failed to set stable ID \"");
        workString.append(stableID);
        workString.append("\": ID is empty, too long, uses the reserved "
                          "prefix \"");
        workString.append(StableID::UNIQUE_PREFIX);
        workString.append("\", or is already in use by another entity");
        throw std::runtime_error{workString};
    }
}

void EngineLuaBindings::setDescription(std::string_view description)
{
    checkMax("Failed to set description: Length", description.size(),
             Item::MAX_DESCRIPTION_LENGTH);

    // All items support the Examine interaction already, so we only need to
    // add the ItemDescription property.
    Item* item{itemInitLua.selfItem};

    // Update the description.
    item->description = description;
}

void EngineLuaBindings::setMaxStackSize(Uint8 newMaxStackSize)
{
    itemInitLua.selfItem->maxStackSize = newMaxStackSize;
}

void EngineLuaBindings::addCombination(std::string_view otherItemID,
                                       std::string_view resultItemID,
                                       std::string_view description)
{
    Item* item{itemInitLua.selfItem};
    checkMax("Failed to add item combination: Description length",
             description.size(), ItemCombination::MAX_DESCRIPTION_LENGTH);
    checkMax("Failed to add item combination: Combination count",
             item->itemCombinations.size() + 1, Item::MAX_COMBINATIONS);

    // Try to add the given combination.
    const Item* otherItem{itemData.findItem(otherItemID)};
    const Item* resultItem{itemData.findItem(resultItemID)};
    if (otherItem && resultItem) {
        item->itemCombinations.emplace_back(otherItem->numericID,
                                            resultItem->numericID,
                                            std::string{description});
    }
    else {
        workString.clear();
        workString.append(
            "Failed to add item combination: Item(s) not found: ");
        if (!otherItem) {
            workString.append("\"");
            workString.append(otherItemID);
            workString.append("\" ");
        }
        if (!resultItem) {
            workString.append("\"");
            workString.append(resultItemID);
            workString.append("\" ");
        }
        throw std::runtime_error{workString};
    }
}

void EngineLuaBindings::say(std::string_view text)
{
    checkMax("Failed to say text: Length", text.size(),
             MAX_DIALOGUE_LINE_TEXT_LENGTH);
    checkMax("Failed to say text: Dialogue event count",
             dialogueLua.dialogueEvents->size() + 1,
             DialogueResponse::MAX_DIALOGUE_EVENTS);

    dialogueLua.dialogueEvents->emplace_back(SayEvent{std::string{text}});
}

void EngineLuaBindings::narrate(std::string_view text)
{
    checkMax("Failed to narrate text: Length", text.size(),
             MAX_DIALOGUE_LINE_TEXT_LENGTH);
    checkMax("Failed to narrate text: Dialogue event count",
             dialogueLua.dialogueEvents->size() + 1,
             DialogueResponse::MAX_DIALOGUE_EVENTS);

    dialogueLua.dialogueEvents->emplace_back(NarrateEvent{std::string{text}});
}

void EngineLuaBindings::setNextTopic(std::string_view topicName)
{
    // Note: The name's validity is checked by DialogueSystem::runChoice, after
    //       the script is ran.
    dialogueLua.nextTopicName = topicName;
}

void EngineLuaBindings::choice(std::string_view displayText,
                               std::string_view actionScript)
{
    choiceIf("", displayText, actionScript);
}

void EngineLuaBindings::choiceIf(std::string_view conditionScript,
                                 std::string_view displayText,
                                 std::string_view actionScript)
{
    checkMax("Failed to add choice: Condition script length",
             conditionScript.size(),
             Dialogue::MAX_CHOICE_CONDITION_SCRIPT_LENGTH);
    checkMax("Failed to add choice: Display text length", displayText.size(),
             Dialogue::MAX_CHOICE_DISPLAY_TEXT_LENGTH);
    checkMax("Failed to add choice: Action script length", actionScript.size(),
             Dialogue::MAX_CHOICE_ACTION_SCRIPT_LENGTH);
    checkMax("Failed to add choice: Choice count",
             currentDialogueTopic->choices.size() + 1, Dialogue::MAX_CHOICES);

    currentDialogueTopic->choices.emplace_back(std::string{conditionScript},
                                               std::string{displayText},
                                               std::string{actionScript});
}

bool EngineLuaBindings::addItem(entt::entity entityToAddTo,
                                std::string_view itemID, Uint8 count)
{
    if (!(world.registry.valid(entityToAddTo))) {
        throw std::runtime_error{"Failed to add item: Invalid entity ID."};
    }

    // Try to add the item, sending update messages appropriately.
    auto result{
        world.inventoryHelper.addItem(entityToAddTo, itemID, count, false)};
    if (result == InventoryHelper::AddResult::InventoryFull) {
        throw std::runtime_error{"Failed to add item: Inventory is full."};
    }
    else if (result == InventoryHelper::AddResult::ItemNotFound) {
        workString.clear();
        workString.append("Failed to add item: Item \"");
        workString.append(itemID);
        workString.append("\" not found.");
        throw std::runtime_error{workString};
    }

    return (result == InventoryHelper::AddResult::Success);
}

bool EngineLuaBindings::removeItem(entt::entity entityToRemoveFrom,
                                   std::string_view itemID, Uint8 count)
{
    if (!(world.registry.valid(entityToRemoveFrom))) {
        throw std::runtime_error{"Failed to remove item: Invalid entity ID."};
    }

    // Try to remove the item, sending update messages appropriately.
    // Note: This will walk the whole inventory, looking for enough copies of
    //       the item to satisfy the given count.
    auto result{world.inventoryHelper.removeItem(entityToRemoveFrom, itemID,
                                                 count, false)};
    if (result == InventoryHelper::RemoveResult::InsufficientItemCount) {
        throw std::runtime_error{
            "Failed to remove item: Insufficient item count."};
    }
    else if (result == InventoryHelper::RemoveResult::InventoryNotFound) {
        throw std::runtime_error{"Failed to remove item: Entity has no "
                                 "Inventory component."};
    }
    else if (result == InventoryHelper::RemoveResult::ItemNotFound) {
        workString.clear();
        workString.append("Failed to remove item: Item \"");
        workString.append(itemID);
        workString.append("\" not found.");
        throw std::runtime_error{workString};
    }

    return (result == InventoryHelper::RemoveResult::Success);
}

std::size_t EngineLuaBindings::getItemCount(entt::entity entityToCount,
                                            std::string_view itemID)
{
    if (!(world.registry.valid(entityToCount))) {
        throw std::runtime_error{
            "Failed to get item count: Invalid entity ID."};
    }

    // Try to return the count for the given item.
    const Item* item{itemData.findItem(itemID)};
    auto* inventory{world.registry.try_get<Inventory>(entityToCount)};
    if (item && inventory) {
        return inventory->getItemCount(item->numericID);
    }
    else if (inventory) {
        throw std::runtime_error{"Failed to get item count: Invalid item ID."};
    }

    // Inventory doesn't exist, so the entity has 0 count of the item by
    // default.
    return 0;
}

std::optional<entt::entity>
    EngineLuaBindings::getEntityByStableID(std::string_view stableID)
{
    entt::entity entity{world.getEntityByStableID(stableID)};
    if (entity == entt::null) {
        return std::nullopt;
    }

    return entity;
}

void EngineLuaBindings::storeUint(StoreTarget target, std::string_view stringID,
                                  Uint32 newValue)
{
    // If we were given an entity, use its store.
    bool valueWasStored{false};
    if (std::holds_alternative<entt::entity>(target)) {
        entt::entity entity{std::get<entt::entity>(target)};
        if (!(world.registry.valid(entity))) {
            throw std::runtime_error{
                "Failed to store value: Invalid entity ID."};
        }

        // Derive string ID in case the user accidentally passed a display
        // name.
        StringHelpers::deriveStringID(stringID, workStringID);

        // Try to store the value.
        StoredValues& storedValues{
            world.registry.get_or_emplace<StoredValues>(entity)};
        valueWasStored = storedValues.storeValue(workStringID, newValue);
    }
    else {
        // We were given GLOBAL, use the global store.
        valueWasStored = world.storeGlobalValue(stringID, newValue);
    }

    if (!valueWasStored) {
        workString.clear();
        workString.append("Failed to store value \"");
        workString.append(stringID);
        workString.append(
            "\": string ID is too long or value limit is reached");
        throw std::runtime_error{workString};
    }
}

void EngineLuaBindings::storeBool(StoreTarget target, std::string_view stringID,
                                  bool newValue)
{
    storeUint(target, stringID, static_cast<Uint32>(newValue));
}

void EngineLuaBindings::storeInt(StoreTarget target, std::string_view stringID,
                                 int newValue)
{
    storeUint(target, stringID, static_cast<Uint32>(newValue));
}

void EngineLuaBindings::storeFloat(StoreTarget target,
                                   std::string_view stringID, float newValue)
{
    static_assert(sizeof(float) == 4, "float is expected to be 4 bytes.");

    // Copy the float's bytes to a Uint32 without converting.
    Uint32 newValueUint{};
    std::memcpy(&newValueUint, &newValue, 4);
    storeUint(target, stringID, newValueUint);
}

void EngineLuaBindings::storeTime(StoreTarget target, std::string_view stringID,
                                  Uint32 newValue)
{
    // Note: Time is only a type to make scripts more readable. It's handled
    //       the same as Uint32.
    storeUint(target, stringID, newValue);
}

void EngineLuaBindings::storeBitSet(StoreTarget target,
                                    std::string_view stringID, Uint32 newValue)
{
    // Note: BitSet is only a type to make scripts more readable. It's handled
    //       the same as Uint32.
    storeUint(target, stringID, newValue);
}

void EngineLuaBindings::storeBit(StoreTarget target, std::string_view stringID,
                                 Uint8 bitToSet, bool newValue)
{
    if (bitToSet > 31) {
        throw std::runtime_error{
            "Failed to store bit: bitToSet must be within range [0, 31]."};
    }

    // This will give us either the current value if it already exists, or
    // 0 (a fresh bit set).
    Uint32 bitSet{getStoredUint(target, stringID)};

    // Set the bit and store the new value.
    bitSet = setBit(bitSet, bitToSet, newValue);

    storeUint(target, stringID, bitSet);
}

Uint32 EngineLuaBindings::getStoredUint(StoreTarget target,
                                        std::string_view stringID)
{
    // If we were given an entity, use its store.
    if (std::holds_alternative<entt::entity>(target)) {
        entt::entity entity{std::get<entt::entity>(target)};
        if (!(world.registry.valid(entity))) {
            throw std::runtime_error{
                "Failed to get stored value: Invalid entity ID."};
        }

        // Try to get the value.
        if (auto* storedValues{world.registry.try_get<StoredValues>(entity)}) {
            // Derive string ID in case the user accidentally passed a display
            // name.
            StringHelpers::deriveStringID(stringID, workStringID);
            return storedValues->getStoredValue(workStringID);
        }
    }
    else {
        // We were given GLOBAL, use the global store.
        return world.getStoredValue(stringID);
    }

    return 0;
}

bool EngineLuaBindings::getStoredBool(StoreTarget target,
                                      std::string_view stringID)
{
    return static_cast<bool>(getStoredUint(target, stringID));
}

int EngineLuaBindings::getStoredInt(StoreTarget target,
                                    std::string_view stringID)
{
    return static_cast<int>(getStoredUint(target, stringID));
}

float EngineLuaBindings::getStoredFloat(StoreTarget target,
                                        std::string_view stringID)
{
    // Copy the stored Uint32's bytes to a float without converting.
    Uint32 storedValue{getStoredUint(target, stringID)};
    float storedValueFloat{};
    std::memcpy(&storedValueFloat, &storedValue, 4);

    return storedValueFloat;
}

Uint32 EngineLuaBindings::getStoredTime(StoreTarget target,
                                        std::string_view stringID)
{
    // Note: Time is only a type to make scripts more readable. It's handled
    //       the same as Uint32.
    return getStoredUint(target, stringID);
}

Uint32 EngineLuaBindings::getStoredBitSet(StoreTarget target,
                                          std::string_view stringID)
{
    // Note: BitSet is only a type to make scripts more readable. It's handled
    //       the same as Uint32.
    return getStoredUint(target, stringID);
}

bool EngineLuaBindings::getStoredBit(StoreTarget target,
                                     std::string_view stringID, Uint8 bitToGet)
{
    if (bitToGet > 31) {
        throw std::runtime_error{
            "Failed to get bit: bitToGet must be within range [0, 31]."};
    }

    // This will give us either the current value if it already exists, or
    // 0 (a fresh bit set).
    Uint32 storedValue{getStoredUint(target, stringID)};

    return getBit(storedValue, bitToGet);
}

Uint32 EngineLuaBindings::setBit(Uint32 bitSet, Uint8 bitToSet, bool newValue)
{
    if (bitToSet > 31) {
        throw std::runtime_error{
            "Failed to set bit: bitToSet must be within range [0, 31]."};
    }

    Uint32 mask{static_cast<Uint32>(1) << bitToSet};
    if (newValue) {
        bitSet |= mask;
    }
    else {
        bitSet &= ~mask;
    }

    return bitSet;
}

bool EngineLuaBindings::getBit(Uint32 bitSet, Uint8 bitToGet)
{
    if (bitToGet > 31) {
        throw std::runtime_error{
            "Failed to get bit: bitToGet must be within range [0, 31]."};
    }

    return (bitSet >> bitToGet) & static_cast<Uint32>(1);
}

Uint32 EngineLuaBindings::getCurrentTime()
{
    time_t timeValue{time(nullptr)};
    return static_cast<Uint32>(timeValue);
}

void EngineLuaBindings::sendSystemMessage(std::string_view message,
                                          ConnectionHandle clientHandle)
{
    network.clientEndpoint.send(clientHandle, SystemMessage{message});
}

void EngineLuaBindings::checkMax(std::string_view valueName, std::size_t value,
                                 std::size_t max) const
{
    if (value > max) {
        throw std::runtime_error{std::string{valueName} + " ("
                                 + std::to_string(value) + ") is over the max ("
                                 + std::to_string(max) + ")."};
    }
}

} // namespace WorldServer
} // namespace AM
