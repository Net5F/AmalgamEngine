#pragma once

#include "ResourceType.h"
#include "EntityGraphicType.h"
#include "Rotation.h"
#include <array>
#include <string>
#include <string_view>

namespace AM
{
namespace ResourceTool
{
/**
 * Helpers for parsing and naming the types that commands use.
 */
class ResourceTypeHelpers
{
public:
    /**
     * Parses a resource type, as given on the command line (e.g. "sprites").
     * Singular forms (e.g. "sprite") are also accepted.
     *
     * @throws CliTool::CommandError (Usage) if the name isn't a valid type.
     */
    static ResourceType parseResourceType(std::string_view typeName);

    /** Returns the type's command line name, e.g. "sprite-sheets". */
    static std::string_view getTypeName(ResourceType type);

    /** Returns the type's name for use in messages, e.g. "sprite sheet". */
    static std::string_view getTypeDisplayName(ResourceType type);

    /** Returns a comma-separated list of every type's command line name. */
    static std::string getTypeNameList();

    /**
     * Parses an entity graphic type name (e.g. "Idle"), case-insensitive.
     *
     * @throws CliTool::CommandError (Usage) if the name isn't a valid type.
     */
    static EntityGraphicType
        parseEntityGraphicType(std::string_view graphicTypeName);

    /** Returns the names of every entity graphic type, comma-separated. */
    static std::string getEntityGraphicTypeNameList();

    /** Returns true if the given value is a real (non-marker) graphic type. */
    static bool isValidEntityGraphicType(EntityGraphicType graphicType);

    /**
     * Parses a direction, either its full name (e.g. "SouthWest") or its
     * abbreviation (e.g. "SW"), case-insensitive.
     *
     * @throws CliTool::CommandError (Usage) if the name isn't a valid
     * direction.
     */
    static Rotation::Direction parseDirection(std::string_view directionName);

    /** Returns the direction's full name, e.g. "SouthWest". */
    static std::string_view getDirectionName(Rotation::Direction direction);

private:
    /** The names that we use for a resource type. */
    struct TypeInfo {
        ResourceType type;
        std::string_view name;
        std::string_view singularName;
        std::string_view displayName;
    };

    static constexpr std::array<TypeInfo, 10> TYPE_INFO{{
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

    static constexpr std::array<std::string_view, Rotation::Direction::Count>
        DIRECTION_NAMES{"South", "SouthWest", "West", "NorthWest",
                        "North", "NorthEast", "East", "SouthEast"};

    static const TypeInfo& getTypeInfo(ResourceType type);

    static bool equalsIgnoreCase(std::string_view a, std::string_view b);
};

} // End namespace ResourceTool
} // End namespace AM
