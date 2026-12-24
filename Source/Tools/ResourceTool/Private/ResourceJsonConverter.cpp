#include "ResourceJsonConverter.h"
#include "ResourceTypeHelpers.h"
#include "CommandError.h"
#include "DataModel.h"
#include "DisplayStrings.h"
#include <algorithm>
#include <cmath>

namespace AM
{
namespace ResourceTool
{
using CliTool::CommandError;
using CliTool::ErrorKind;
using namespace ResourceImporter;

nlohmann::ordered_json ResourceJsonConverter::getAll(DataModel& dataModel,
                                                     ResourceType type)
{
    nlohmann::ordered_json resources = nlohmann::ordered_json::array();
    forEachResource(
        dataModel, type,
        [&](const std::string&, nlohmann::ordered_json resourceJson) {
            resources.push_back(std::move(resourceJson));
        });
    return resources;
}

nlohmann::ordered_json ResourceJsonConverter::get(DataModel& dataModel,
                                                  ResourceType type,
                                                  std::string_view name)
{
    nlohmann::ordered_json result = nullptr;
    forEachResource(dataModel, type,
                    [&](const std::string& displayName,
                        nlohmann::ordered_json resourceJson) {
                        if (result.is_null() && (displayName == name)) {
                            result = std::move(resourceJson);
                        }
                    });

    if (result.is_null()) {
        throw CommandError{
            ErrorKind::NotFound,
            "No " + std::string{ResourceTypeHelpers::getTypeDisplayName(type)}
                + " named \"" + std::string{name} + "\"."};
    }
    return result;
}

nlohmann::ordered_json
    ResourceJsonConverter::getGraphicName(DataModel& dataModel,
                                          GraphicID graphicID)
{
    if (!graphicID) {
        return nullptr;
    }
    return dataModel.getGraphic(graphicID).getDisplayName();
}

template<typename Func>
void ResourceJsonConverter::forEachResource(DataModel& dataModel,
                                            ResourceType type, Func&& func)
{
    switch (type) {
        case ResourceType::SpriteSheet:
            for (const auto& [id, value] :
                 dataModel.spriteModel.getSpriteSheetMap()) {
                func(value.displayName, toJson(dataModel, value));
            }
            break;
        case ResourceType::Sprite:
            for (const auto& [id, value] :
                 dataModel.spriteModel.getSpriteMap()) {
                func(value.displayName, toJson(dataModel, value));
            }
            break;
        case ResourceType::Animation:
            for (const auto& [id, value] :
                 dataModel.animationModel.getAnimationMap()) {
                func(value.displayName, toJson(dataModel, value));
            }
            break;
        case ResourceType::BoundingBox:
            for (const auto& [id, value] :
                 dataModel.boundingBoxModel.getBoundingBoxMap()) {
                func(value.displayName, toJson(value));
            }
            break;
        case ResourceType::Terrain:
            for (const auto& [id, value] :
                 dataModel.graphicSetModel.getTerrainMap()) {
                func(value.displayName,
                     toJson(dataModel, value, TERRAIN_SLOT_NAMES));
            }
            break;
        case ResourceType::Floor:
            for (const auto& [id, value] :
                 dataModel.graphicSetModel.getFloorMap()) {
                func(value.displayName,
                     toJson(dataModel, value, getDirectionNames()));
            }
            break;
        case ResourceType::Wall:
            for (const auto& [id, value] :
                 dataModel.graphicSetModel.getWallMap()) {
                func(value.displayName,
                     toJson(dataModel, value, WALL_SLOT_NAMES));
            }
            break;
        case ResourceType::Object:
            for (const auto& [id, value] :
                 dataModel.graphicSetModel.getObjectMap()) {
                func(value.displayName,
                     toJson(dataModel, value, getDirectionNames()));
            }
            break;
        case ResourceType::Entity:
            for (const auto& [id, value] :
                 dataModel.entityGraphicSetModel.getEntityMap()) {
                func(value.displayName, toJson(dataModel, value));
            }
            break;
        case ResourceType::Icon:
            for (const auto& [id, value] : dataModel.iconModel.getIconMap()) {
                func(value.displayName, toJson(value));
            }
            break;
    }
}

nlohmann::ordered_json
    ResourceJsonConverter::toJson(DataModel& dataModel,
                                  const EditorSpriteSheet& spriteSheet)
{
    nlohmann::ordered_json json{{"name", spriteSheet.displayName},
                                {"numericID", spriteSheet.numericID},
                                {"textureWidth", spriteSheet.textureWidth},
                                {"textureHeight", spriteSheet.textureHeight},
                                {"spriteCount", spriteSheet.spriteIDs.size()}};
    json["sprites"] = nlohmann::ordered_json::array();
    for (SpriteID spriteID : spriteSheet.spriteIDs) {
        json["sprites"].push_back(
            dataModel.spriteModel.getSprite(spriteID).displayName);
    }
    return json;
}

nlohmann::ordered_json ResourceJsonConverter::toJson(DataModel& dataModel,
                                                     const EditorSprite& sprite)
{
    // Find the sprite's parent sheet.
    nlohmann::ordered_json sheetName = nullptr;
    for (const auto& [sheetID, spriteSheet] :
         dataModel.spriteModel.getSpriteSheetMap()) {
        if (std::ranges::contains(spriteSheet.spriteIDs, sprite.numericID)) {
            sheetName = spriteSheet.displayName;
            break;
        }
    }

    nlohmann::ordered_json json{{"name", sprite.displayName},
                                {"numericID", sprite.numericID},
                                {"sheet", sheetName},
                                {"imagePath", sprite.imagePath},
                                {"textureExtent", toJson(sprite.textureExtent)},
                                {"stageOrigin",
                                 {{"x", toNumber(sprite.stageOrigin.x)},
                                  {"y", toNumber(sprite.stageOrigin.y)}}},
                                {"collisionEnabled", sprite.collisionEnabled},
                                {"premultiplyAlpha", sprite.premultiplyAlpha}};
    addModelBounds(json, dataModel, sprite.modelBoundsID,
                   sprite.customModelBounds);
    return json;
}

nlohmann::ordered_json
    ResourceJsonConverter::toJson(DataModel& dataModel,
                                  const EditorAnimation& animation)
{
    nlohmann::ordered_json json{
        {"name", animation.displayName},
        {"numericID", animation.numericID},
        {"frameCount", animation.frameCount},
        {"fps", animation.fps},
        {"loopStartFrame", animation.loopStartFrame},
        {"collisionEnabled", animation.collisionEnabled}};
    json["frames"] = nlohmann::ordered_json::array();
    for (const EditorAnimation::Frame& frame : animation.frames) {
        json["frames"].push_back({{"frame", frame.frameNumber},
                                  {"sprite", frame.sprite.get().displayName}});
    }
    addModelBounds(json, dataModel, animation.modelBoundsID,
                   animation.customModelBounds);
    if (animation.entityAlignmentAnchor) {
        const Vector3& anchor{*(animation.entityAlignmentAnchor)};
        json["entityAlignmentAnchor"] = {{"x", toNumber(anchor.x)},
                                         {"y", toNumber(anchor.y)},
                                         {"z", toNumber(anchor.z)}};
    }
    else {
        json["entityAlignmentAnchor"] = nullptr;
    }
    return json;
}

nlohmann::ordered_json
    ResourceJsonConverter::toJson(const EditorBoundingBox& boundingBox)
{
    return {{"name", boundingBox.displayName},
            {"numericID", boundingBox.numericID},
            {"bounds", toJson(boundingBox.modelBounds)}};
}

template<typename T, std::size_t N>
nlohmann::ordered_json ResourceJsonConverter::toJson(
    DataModel& dataModel, const T& graphicSet,
    const std::array<std::string_view, N>& slotNames)
{
    nlohmann::ordered_json json{{"name", graphicSet.displayName},
                                {"numericID", graphicSet.numericID}};
    json["slots"] = nlohmann::ordered_json::object();
    for (std::size_t i{0}; i < N; ++i) {
        json["slots"][std::string{slotNames[i]}]
            = getGraphicName(dataModel, graphicSet.graphicIDs[i]);
    }
    return json;
}

nlohmann::ordered_json
    ResourceJsonConverter::toJson(DataModel& dataModel,
                                  const EditorEntityGraphicSet& graphicSet)
{
    nlohmann::ordered_json json{{"name", graphicSet.displayName},
                                {"numericID", graphicSet.numericID}};

    // Add the graphics in enum order, so the output is stable.
    json["graphics"] = nlohmann::ordered_json::object();
    for (Uint8 i{0}; i < static_cast<Uint8>(EntityGraphicType::PROJECT_END);
         ++i) {
        auto graphicType{static_cast<EntityGraphicType>(i)};
        auto it{graphicSet.graphicIDs.find(graphicType)};
        if (!(ResourceTypeHelpers::isValidEntityGraphicType(graphicType))
            || (it == graphicSet.graphicIDs.end())) {
            continue;
        }

        nlohmann::ordered_json& directions{
            json["graphics"][DisplayStrings::get(graphicType)]};
        directions = nlohmann::ordered_json::object();
        for (Uint8 direction{0}; direction < Rotation::Direction::Count;
             ++direction) {
            directions[std::string{ResourceTypeHelpers::getDirectionName(
                static_cast<Rotation::Direction>(direction))}]
                = getGraphicName(dataModel, it->second[direction]);
        }
    }
    return json;
}

nlohmann::ordered_json ResourceJsonConverter::toJson(const EditorIcon& icon)
{
    return {{"name", icon.displayName},
            {"numericID", icon.numericID},
            {"sheet", icon.parentIconSheetPath},
            {"textureExtent", toJson(icon.textureExtent)}};
}

nlohmann::ordered_json
    ResourceJsonConverter::toJson(const BoundingBox& boundingBox)
{
    return {{"minX", toNumber(boundingBox.min.x)},
            {"minY", toNumber(boundingBox.min.y)},
            {"minZ", toNumber(boundingBox.min.z)},
            {"maxX", toNumber(boundingBox.max.x)},
            {"maxY", toNumber(boundingBox.max.y)},
            {"maxZ", toNumber(boundingBox.max.z)}};
}

nlohmann::ordered_json ResourceJsonConverter::toJson(const SDL_FRect& rect)
{
    return {{"x", toNumber(rect.x)},
            {"y", toNumber(rect.y)},
            {"w", toNumber(rect.w)},
            {"h", toNumber(rect.h)}};
}

nlohmann::ordered_json ResourceJsonConverter::toNumber(float value)
{
    return std::round(static_cast<double>(value) * 10000.0) / 10000.0;
}

void ResourceJsonConverter::addModelBounds(nlohmann::ordered_json& json,
                                           DataModel& dataModel,
                                           BoundingBoxID modelBoundsID,
                                           const BoundingBox& customModelBounds)
{
    const auto& boundingBoxMap{dataModel.boundingBoxModel.getBoundingBoxMap()};
    if (!modelBoundsID) {
        json["boundingBox"] = nullptr;
        json["modelBounds"] = toJson(customModelBounds);
    }
    else if (auto it{boundingBoxMap.find(modelBoundsID)};
             it != boundingBoxMap.end()) {
        json["boundingBox"] = it->second.displayName;
        json["modelBounds"] = toJson(it->second.modelBounds);
    }
    else {
        // The bounding box was deleted without updating this graphic.
        json["boundingBox"] = nullptr;
        json["modelBounds"] = nullptr;
        json["warning"] = "References a bounding box that no longer exists (ID "
                          + std::to_string(modelBoundsID) + ").";
    }
}

std::array<std::string_view, Rotation::Direction::Count>
    ResourceJsonConverter::getDirectionNames()
{
    std::array<std::string_view, Rotation::Direction::Count> names{};
    for (Uint8 i{0}; i < Rotation::Direction::Count; ++i) {
        names[i] = ResourceTypeHelpers::getDirectionName(
            static_cast<Rotation::Direction>(i));
    }
    return names;
}

} // End namespace ResourceTool
} // End namespace AM
