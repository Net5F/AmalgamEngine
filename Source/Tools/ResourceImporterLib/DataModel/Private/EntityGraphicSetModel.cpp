#include "EntityGraphicSetModel.h"
#include "DataModel.h"
#include "PersistentIDHelpers.h"
#include "StringHelpers.h"
#include "nlohmann/json.hpp"
#include <algorithm>

namespace AM
{
namespace ResourceImporter
{
EntityGraphicSetModel::EntityGraphicSetModel(DataModel& inDataModel)
: dataModel{inDataModel}
, entityIDPool{IDPool::ReservationStrategy::MarchForward,
               PersistentIDHelpers::getIDCount<EntityGraphicSetID>()}
, errorString{}
, entityAddedSig{}
, entityRemovedSig{}
, entitySlotChangedSig{}
, entityDisplayNameChangedSig{}
, entityAdded{entityAddedSig}
, entityRemoved{entityRemovedSig}
, entitySlotChanged{entitySlotChangedSig}
, entityDisplayNameChanged{entityDisplayNameChangedSig}
{
    // Reserve the null ID (the engine provides it in code, so we don't need it
    // in the json).
    entityIDPool.reserveID();
}

bool EntityGraphicSetModel::load(const nlohmann::json& json)
{
    try {
        for (auto& entityJson : json.at("entities").items()) {
            if (!parseEntityGraphicSet(entityJson.value())) {
                resetModelState();
                return false;
            }
        }

        // Restore the next ID, so removed IDs aren't reused.
        if (!PersistentIDHelpers::loadNextID<EntityGraphicSetID>(
                json, "entities", entityIDPool, errorString)) {
            resetModelState();
            return false;
        }
    } catch (nlohmann::json::exception& e) {
        resetModelState();
        errorString = "Parse failure - ";
        errorString += e.what();
        return false;
    }

    return true;
}

void EntityGraphicSetModel::save(nlohmann::json& json)
{
    json["entities"] = nlohmann::json::array();

    // Fill the json with each entity graphic set in the model.
    // Note: We encourage people to always have an Idle South graphic (since
    //       that's what we use in any situation that needs a default), but
    //       we don't require it. If they end up with an unclickable entity
    //       because they didn't add any graphics to a set, they can easily fix
    //       it.
    int i{0};
    for (auto& graphicSetPair : entityMap) {
        EditorEntityGraphicSet& graphicSet{graphicSetPair.second};
        json["entities"][i]["displayName"] = graphicSet.displayName;
        json["entities"][i]["numericID"] = graphicSet.numericID;

        // Note: Types/Values are parallel arrays to save file space. If we
        //       switch to a binary format, they can be combined into a single
        //       struct or used as key/value in a map.
        for (auto& [entityGraphicType, graphicID] : graphicSet.graphicIDs) {
            json["entities"][i]["graphicIDTypes"].push_back(entityGraphicType);
            json["entities"][i]["graphicIDValues"].push_back(graphicID);
        }

        i++;
    }

    PersistentIDHelpers::saveNextID(json, "entities", entityIDPool);
}

EntityGraphicSetID EntityGraphicSetModel::addEntity()
{
    EntityGraphicSetID numericID{};
    if (!PersistentIDHelpers::reserveNewID(entityIDPool, "entity graphic set",
                                           numericID, errorString)) {
        return NULL_ENTITY_GRAPHIC_SET_ID;
    }

    // Generate a unique name.
    int nameCount{0};
    std::string displayName{"NewEntity"};
    while (!graphicSetNameIsUnique(numericID, displayName)) {
        displayName = "NewEntity" + std::to_string(nameCount);
        nameCount++;
    }

    // Add the new, empty graphic set to the map.
    entityMap.emplace(numericID,
                      EditorEntityGraphicSet{numericID, displayName});
    EditorEntityGraphicSet& graphicSet{entityMap[numericID]};
    graphicSet.graphicIDs.emplace(
        EntityGraphicType::Idle,
        std::array<GraphicID, Rotation::Direction::Count>{
            /* NULL_GRAPHIC_ID */});

    // Signal the new graphic set to the UI.
    entityAddedSig.publish(numericID, graphicSet);

    // Set the new graphic set as the active library item.
    dataModel.setActiveGraphicSet(GraphicSet::Type::Entity, numericID);

    return numericID;
}

void EntityGraphicSetModel::remEntity(EntityGraphicSetID entityID)
{
    // Find the entity in the map.
    auto entityIt{entityMap.find(entityID)};
    if (entityIt == entityMap.end()) {
        LOG_FATAL("Invalid ID while removing entity.");
    }

    // Free the entity's ID.
    entityIDPool.freeID(entityID);

    // Erase the entity.
    entityMap.erase(entityIt);

    // Signal that the graphic set was erased.
    entityRemovedSig.publish(entityID);
}

const EditorEntityGraphicSet&
    EntityGraphicSetModel::getEntity(EntityGraphicSetID entityID)
{
    auto entityIt{entityMap.find(entityID)};
    if (entityIt == entityMap.end()) {
        LOG_FATAL("Tried to get entity with invalid ID: {}", entityID);
    }

    return entityIt->second;
}

void EntityGraphicSetModel::setEntityDisplayName(
    EntityGraphicSetID graphicSetID, const std::string& newDisplayName)
{
    auto graphicSetPair{entityMap.find(graphicSetID)};
    if (graphicSetPair == entityMap.end()) {
        LOG_FATAL("Tried to set name using invalid graphic set ID.");
    }

    // Set the new display name and make it unique.
    // Note: All characters that a user can enter are valid in the display
    //       name string, so we don't need to validate.
    int appendedNum{0};
    std::string uniqueDisplayName{newDisplayName};
    while (!graphicSetNameIsUnique(graphicSetID, uniqueDisplayName)) {
        uniqueDisplayName = newDisplayName + std::to_string(appendedNum);
        appendedNum++;
    }

    EditorEntityGraphicSet& graphicSet{graphicSetPair->second};
    graphicSet.displayName = uniqueDisplayName;

    // Signal the change.
    entityDisplayNameChangedSig.publish(graphicSetID, graphicSet.displayName);
}

void EntityGraphicSetModel::setEntitySlot(EntityGraphicSetID graphicSetID,
                                          EntityGraphicType graphicType,
                                          Rotation::Direction direction,
                                          GraphicID newGraphicID)
{
    auto graphicSetPair{entityMap.find(graphicSetID)};
    if (graphicSetPair == entityMap.end()) {
        LOG_FATAL("Tried to set slot using invalid graphic set ID.");
    }

    // If newGraphicID is non-null, update or add it to the map.
    EditorEntityGraphicSet& graphicSet{graphicSetPair->second};
    if (newGraphicID) {
        graphicSet.graphicIDs[graphicType].at(direction) = newGraphicID;
    }
    // newGraphicID is null. Clear the slot.
    else if (auto graphicIDsIt{graphicSet.graphicIDs.find(graphicType)};
             graphicIDsIt != graphicSet.graphicIDs.end()) {
        auto& graphicIDArr{graphicIDsIt->second};
        graphicIDArr.at(direction) = NULL_GRAPHIC_ID;

        // If a non-Idle array is now empty, erase this type from the map.
        // Note: Idle is never erased, since it's always expected to exist.
        if ((graphicType != EntityGraphicType::Idle)
            && std::ranges::all_of(graphicIDArr, [](GraphicID id) {
                   return id == NULL_GRAPHIC_ID;
               })) {
            graphicSet.graphicIDs.erase(graphicIDsIt);
        }
    }

    // Signal the change.
    entitySlotChangedSig.publish(graphicSetID, graphicType, direction,
                                 newGraphicID);
}

void EntityGraphicSetModel::resetModelState()
{
    entityMap.clear();
    entityIDPool.freeAllIDs();

    // Re-reserve the null ID (the constructor reserved it).
    entityIDPool.reserveID();
}

void EntityGraphicSetModel::removeGraphicIDFromSets(GraphicID graphicID)
{
    // For each graphic set in the map.
    for (auto& pair : entityMap) {
        EditorEntityGraphicSet& graphicSet{pair.second};

        // For each graphic type in the set.
        auto& graphicIDs{graphicSet.graphicIDs};
        for (auto it{graphicIDs.begin()}; it != graphicIDs.end();) {
            auto& graphicIDArr{it->second};

            // For each graphic in the array.
            for (int i{0}; i < Rotation::Direction::Count; ++i) {
                // If graphicID is present, erase it and signal.
                if (graphicIDArr.at(i) == graphicID) {
                    graphicIDArr.at(i) = NULL_GRAPHIC_ID;
                    entitySlotChangedSig.publish(
                        graphicSet.numericID, it->first,
                        static_cast<Rotation::Direction>(i), NULL_GRAPHIC_ID);
                }
            }

            // If a non-Idle array is now empty, erase this type from the map.
            if ((it->first != EntityGraphicType::Idle)
                && std::ranges::all_of(graphicIDArr, [](GraphicID id) {
                       return id == NULL_GRAPHIC_ID;
                   })) {
                it = graphicIDs.erase(it);
            }
            else {
                it++;
            }
        }
    }
}

const std::string& EntityGraphicSetModel::getErrorString()
{
    return errorString;
}

bool EntityGraphicSetModel::parseEntityGraphicSet(
    const nlohmann::json& graphicSetJson)
{
    // Load the saved ID, so that world data that refers to it stays valid.
    EntityGraphicSetID numericID{};
    if (!PersistentIDHelpers::reserveSavedID(graphicSetJson, entityMap,
                                             entityIDPool, "Entity graphic set",
                                             numericID, errorString)) {
        return false;
    }

    // If the display name isn't unique, error.
    std::string displayName{
        graphicSetJson.at("displayName").get<std::string>()};
    if (!graphicSetNameIsUnique(numericID, displayName)) {
        errorString = "Entity display name isn't unique: ";
        errorString += displayName.c_str();
        return false;
    }

    // Add the graphic set's graphics.
    // Note: Types/Values are parallel arrays to save file space. If we switch
    //       to a binary format, they can be combined into a single struct or
    //       used as key/value in a map.
    const auto& graphicIDTypesJson{graphicSetJson.at("graphicIDTypes")};
    const auto& graphicIDValuesJson{graphicSetJson.at("graphicIDValues")};
    std::unordered_map<EntityGraphicType,
                       std::array<GraphicID, Rotation::Direction::Count>>
        graphicIDs{};
    for (std::size_t i{0}; i < graphicIDTypesJson.size(); ++i) {
        EntityGraphicType graphicType{
            graphicIDTypesJson.at(i).get<EntityGraphicType>()};
        const auto& graphicIDArr{graphicIDValuesJson.at(i)};

        graphicIDs.emplace(graphicType, graphicIDArr);
    }

    // If Idle isn't present, error (must always be present).
    if (!(graphicIDs.contains(EntityGraphicType::Idle))) {
        errorString = "Entity is missing Idle graphics: ";
        errorString += displayName.c_str();
        return false;
    }

    // Save the graphic set in the appropriate map.
    entityMap.emplace(
        numericID, EditorEntityGraphicSet{numericID, displayName, graphicIDs});

    // Signal the new graphic set to the UI.
    EditorEntityGraphicSet& graphicSet{entityMap[numericID]};
    entityAddedSig.publish(numericID, graphicSet);

    return true;
}

bool EntityGraphicSetModel::graphicSetNameIsUnique(
    EntityGraphicSetID graphicSetID, const std::string& displayName)
{
    // Dumbly look through all names for a match.
    // TODO: Eventually, this should change to a name map that we keep updated.
    bool isUnique{true};
    for (const auto& graphicSetPair : entityMap) {
        int idToCheck{graphicSetPair.first};
        const EditorEntityGraphicSet& graphicSet{graphicSetPair.second};

        if ((idToCheck != graphicSetID)
            && (displayName == graphicSet.displayName)) {
            isUnique = false;
        }
    }

    return isUnique;
}

const EditorEntityGraphicSet*
    EntityGraphicSetModel::getEntity(std::string_view displayName) const
{
    for (const auto& [graphicSetID, graphicSet] : entityMap) {
        if (graphicSet.displayName == displayName) {
            return &graphicSet;
        }
    }

    return nullptr;
}

const std::map<EntityGraphicSetID, EditorEntityGraphicSet>&
    EntityGraphicSetModel::getEntityMap() const
{
    return entityMap;
}

} // End namespace ResourceImporter
} // End namespace AM
