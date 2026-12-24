#pragma once

#include "ResourceType.h"
#include "BoundingBoxID.h"
#include "GraphicID.h"
#include "Rotation.h"
#include "Terrain.h"
#include "Wall.h"
#include "nlohmann/json.hpp"
#include <array>
#include <string_view>

struct SDL_FRect;

namespace AM
{
struct BoundingBox;

namespace ResourceImporter
{
class DataModel;
struct EditorSpriteSheet;
struct EditorSprite;
struct EditorAnimation;
struct EditorBoundingBox;
struct EditorEntityGraphicSet;
struct EditorIcon;
} // namespace ResourceImporter

namespace ResourceTool
{
/**
 * Converts resource data into the JSON that ResourceTool's commands output.
 *
 * Every resource object has "name" and "numericID" fields, followed by
 * type-specific fields. Graphics (sprites or animations) are referred to by
 * name, with null meaning "no graphic".
 */
class ResourceJsonConverter
{
public:
    /**
     * Returns every resource of the given type, ordered by numeric ID.
     */
    static nlohmann::ordered_json getAll(ResourceImporter::DataModel& dataModel,
                                         ResourceType type);

    /**
     * Returns the resource of the given type with the given name.
     *
     * @throws CliTool::CommandError (NotFound) if there isn't one.
     */
    static nlohmann::ordered_json get(ResourceImporter::DataModel& dataModel,
                                      ResourceType type, std::string_view name);

    /**
     * Returns the given graphic's name, or null if graphicID is null.
     */
    static nlohmann::ordered_json
        getGraphicName(ResourceImporter::DataModel& dataModel,
                       GraphicID graphicID);

private:
    static constexpr std::array<std::string_view, Terrain::Height::Count>
        TERRAIN_SLOT_NAMES{"Flat", "OneThird", "TwoThird", "Full"};
    static constexpr std::array<std::string_view, Wall::Type::Count>
        WALL_SLOT_NAMES{"West", "North", "NorthWestGapFill",
                        "NorthEastGapFill"};

    /** Calls the given function with each resource of the given type. */
    template<typename Func>
    static void forEachResource(ResourceImporter::DataModel& dataModel,
                                ResourceType type, Func&& func);

    static nlohmann::ordered_json
        toJson(ResourceImporter::DataModel& dataModel,
               const ResourceImporter::EditorSpriteSheet& spriteSheet);
    static nlohmann::ordered_json
        toJson(ResourceImporter::DataModel& dataModel,
               const ResourceImporter::EditorSprite& sprite);
    static nlohmann::ordered_json
        toJson(ResourceImporter::DataModel& dataModel,
               const ResourceImporter::EditorAnimation& animation);
    static nlohmann::ordered_json
        toJson(const ResourceImporter::EditorBoundingBox& boundingBox);
    /** Converts a tile graphic set, naming its slots with the given names. */
    template<typename T, std::size_t N>
    static nlohmann::ordered_json
        toJson(ResourceImporter::DataModel& dataModel, const T& graphicSet,
               const std::array<std::string_view, N>& slotNames);
    static nlohmann::ordered_json
        toJson(ResourceImporter::DataModel& dataModel,
               const ResourceImporter::EditorEntityGraphicSet& graphicSet);
    static nlohmann::ordered_json
        toJson(const ResourceImporter::EditorIcon& icon);
    static nlohmann::ordered_json toJson(const BoundingBox& boundingBox);
    static nlohmann::ordered_json toJson(const SDL_FRect& rect);

    /**
     * Returns the given float as a JSON number, rounded to 4 decimal places.
     * Our floats are stored as single precision, so without rounding they
     * print as e.g. 26.399999618530273.
     */
    static nlohmann::ordered_json toNumber(float value);

    /**
     * Adds "boundingBox" (the shared bounding box's name, or null if the
     * graphic uses custom bounds) and "modelBounds" (the resolved bounds).
     */
    static void addModelBounds(nlohmann::ordered_json& json,
                               ResourceImporter::DataModel& dataModel,
                               BoundingBoxID modelBoundsID,
                               const BoundingBox& customModelBounds);

    static std::array<std::string_view, Rotation::Direction::Count>
        getDirectionNames();
};

} // End namespace ResourceTool
} // End namespace AM
