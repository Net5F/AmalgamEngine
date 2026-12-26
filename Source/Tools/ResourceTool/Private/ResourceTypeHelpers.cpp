#include "ResourceTypeHelpers.h"
#include "CommandError.h"
#include "DisplayStrings.h"
#include <algorithm>
#include <cctype>

namespace AM
{
namespace ResourceTool
{
using CliTool::CommandError;
using CliTool::ErrorKind;

const std::array<ResourceTypeHelpers::TypeInfo, 10>
    ResourceTypeHelpers::TYPE_INFO{{
        {ResourceType::SpriteSheet, "sprite-sheets", "sprite-sheet",
         "sprite sheet"},
        {ResourceType::Sprite, "sprites", "sprite", "sprite"},
        {ResourceType::Animation, "animations", "animation", "animation"},
        {ResourceType::BoundingBox, "bounding-boxes", "bounding-box",
         "bounding box"},
        {ResourceType::Terrain, "terrain", "terrain", "terrain graphic set"},
        {ResourceType::Floor, "floors", "floor", "floor graphic set"},
        {ResourceType::Wall, "walls", "wall", "wall graphic set"},
        {ResourceType::Object, "objects", "object", "object graphic set"},
        {ResourceType::Entity, "entities", "entity", "entity graphic set"},
        {ResourceType::Icon, "icons", "icon", "icon"},
    }};

const std::array<std::string_view, Rotation::Direction::Count>
    ResourceTypeHelpers::DIRECTION_NAMES{"South", "SouthWest", "West",
                                         "NorthWest", "North", "NorthEast",
                                         "East", "SouthEast"};

ResourceType ResourceTypeHelpers::parseResourceType(std::string_view typeName)
{
    for (const TypeInfo& typeInfo : TYPE_INFO) {
        if ((typeName == typeInfo.name)
            || (typeName == typeInfo.singularName)) {
            return typeInfo.type;
        }
    }

    throw CommandError{ErrorKind::Usage,
                       "Unknown type: \"" + std::string{typeName}
                           + "\". Valid types: " + getTypeNameList() + "."};
}

std::string_view ResourceTypeHelpers::getTypeName(ResourceType type)
{
    return getTypeInfo(type).name;
}

std::string_view ResourceTypeHelpers::getTypeDisplayName(ResourceType type)
{
    return getTypeInfo(type).displayName;
}

std::string ResourceTypeHelpers::getTypeNameList()
{
    std::string list{};
    for (const TypeInfo& typeInfo : TYPE_INFO) {
        if (!(list.empty())) {
            list += ", ";
        }
        list += typeInfo.name;
    }
    return list;
}

bool ResourceTypeHelpers::isValidEntityGraphicType(
    EntityGraphicType graphicType)
{
    // Note: This matches the range that ResourceImporter's UI uses.
    bool isEngineGraphicType{graphicType > EntityGraphicType::NotSet
                             && graphicType < EntityGraphicType::PROJECT_START};
    bool isProjectGraphicType{graphicType > EntityGraphicType::PROJECT_START
                              && graphicType < EntityGraphicType::PROJECT_END};
    return isEngineGraphicType || isProjectGraphicType;
}

EntityGraphicType ResourceTypeHelpers::parseEntityGraphicType(
    std::string_view graphicTypeName)
{
    for (Uint8 i{0}; i < static_cast<Uint8>(EntityGraphicType::PROJECT_END);
         ++i) {
        EntityGraphicType graphicType{static_cast<EntityGraphicType>(i)};
        if (isValidEntityGraphicType(graphicType)
            && equalsIgnoreCase(graphicTypeName,
                                DisplayStrings::get(graphicType))) {
            return graphicType;
        }
    }

    throw CommandError{ErrorKind::Usage,
                       "Unknown graphic type: \"" + std::string{graphicTypeName}
                           + "\". Valid graphic types: "
                           + getEntityGraphicTypeNameList() + "."};
}

std::string ResourceTypeHelpers::getEntityGraphicTypeNameList()
{
    std::string list{};
    for (Uint8 i{0}; i < static_cast<Uint8>(EntityGraphicType::PROJECT_END);
         ++i) {
        EntityGraphicType graphicType{static_cast<EntityGraphicType>(i)};
        if (isValidEntityGraphicType(graphicType)) {
            if (!(list.empty())) {
                list += ", ";
            }
            list += DisplayStrings::get(graphicType);
        }
    }
    return list;
}

Rotation::Direction
    ResourceTypeHelpers::parseDirection(std::string_view directionName)
{
    for (Uint8 i{0}; i < Rotation::Direction::Count; ++i) {
        auto direction{static_cast<Rotation::Direction>(i)};
        if (equalsIgnoreCase(directionName, DIRECTION_NAMES[i])
            || equalsIgnoreCase(directionName,
                                DisplayStrings::get(direction))) {
            return direction;
        }
    }

    throw CommandError{ErrorKind::Usage,
                       "Unknown direction: \"" + std::string{directionName}
                           + "\". Valid directions: South, SouthWest, West, "
                             "NorthWest, North, NorthEast, East, SouthEast "
                             "(or S, SW, W, NW, N, NE, E, SE)."};
}

std::string_view
    ResourceTypeHelpers::getDirectionName(Rotation::Direction direction)
{
    return DIRECTION_NAMES.at(direction);
}

const ResourceTypeHelpers::TypeInfo&
    ResourceTypeHelpers::getTypeInfo(ResourceType type)
{
    return *std::ranges::find(TYPE_INFO, type, &TypeInfo::type);
}

bool ResourceTypeHelpers::equalsIgnoreCase(std::string_view a,
                                           std::string_view b)
{
    return std::ranges::equal(a, b, [](unsigned char x, unsigned char y) {
        return std::tolower(x) == std::tolower(y);
    });
}

} // End namespace ResourceTool
} // End namespace AM
