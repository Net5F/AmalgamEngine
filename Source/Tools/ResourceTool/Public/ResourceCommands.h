#pragma once

#include "ResourceType.h"
#include "CommandDef.h"
#include "BoundingBoxID.h"
#include "GraphicID.h"
#include "nlohmann/json.hpp"
#include <string>
#include <string_view>
#include <vector>

namespace AM
{
namespace CliTool
{
class CliTool;
}

namespace ResourceImporter
{
class DataModel;
}

namespace ResourceTool
{
class ResourceSession;

/**
 * ResourceTool's commands.
 */
class ResourceCommands
{
public:
    /**
     * Adds ResourceTool's commands and global options to the given tool.
     *
     * The commands operate on the given session, which must outlive the tool.
     */
    static void registerAll(CliTool::CliTool& tool, ResourceSession& session);

private:
    /** Shown in the help of commands that change sprite sheet layouts. */
    static constexpr const char* EXPORT_REMINDER{
        "Run \"export\" afterwards to update the sprite sheet images."};

    /** The JSON key that list and mutation results use for their
        resource(s). */
    static constexpr const char* RESOURCE_KEY{"resource"};

    //-------------------------------------------------------------------------
    // Commands
    //-------------------------------------------------------------------------
    static CliTool::CommandDef listCommand(ResourceSession& session);
    static CliTool::CommandDef showCommand(ResourceSession& session);
    static CliTool::CommandDef addEntityCommand(ResourceSession& session);
    static CliTool::CommandDef setEntitySlotCommand(ResourceSession& session);
    static CliTool::CommandDef addBoundingBoxCommand(ResourceSession& session);
    static CliTool::CommandDef setSpriteBoundsCommand(ResourceSession& session);
    static CliTool::CommandDef renameCommand(ResourceSession& session);
    static CliTool::CommandDef removeCommand(ResourceSession& session);
    static CliTool::CommandDef exportCommand(ResourceSession& session);

    /** Formats the list command's result as a table. */
    static std::string formatList(const nlohmann::ordered_json& result);

    //-------------------------------------------------------------------------
    // Helpers
    //-------------------------------------------------------------------------
    static std::string quote(std::string_view text);

    /** Returns "a <type>" or "an <type>", e.g. "an entity graphic set". */
    static std::string withArticle(ResourceType type);

    /**
     * Returns *resource, or throws a NotFound error if it's null.
     */
    template<typename T>
    static const T& require(const T* resource, ResourceType type,
                            std::string_view name);

    /**
     * Finds the resource of the given type with the given name, and returns
     * its numeric ID through outID.
     *
     * @return true if the resource was found, else false.
     */
    static bool findResourceID(ResourceImporter::DataModel& dataModel,
                               ResourceType type, std::string_view name,
                               int& outID);

    /**
     * Returns the numeric ID of the resource of the given type with the given
     * name, or throws a NotFound error if there isn't one.
     */
    static int requireResourceID(ResourceImporter::DataModel& dataModel,
                                 ResourceType type, std::string_view name);

    /**
     * Resolves a graphic argument: a sprite or animation name, optionally
     * prefixed with "sprite:" or "animation:" to disambiguate, or "none".
     *
     * @return The graphic's ID, or NULL_GRAPHIC_ID for "none".
     */
    static GraphicID resolveGraphic(ResourceImporter::DataModel& dataModel,
                                    std::string_view graphicArg);

    /**
     * Throws a Conflict error if a resource of the given type already has the
     * given name.
     */
    static void requireNameIsFree(ResourceImporter::DataModel& dataModel,
                                  ResourceType type, std::string_view name);

    static void requireNonEmptyName(std::string_view name);

    /** Builds a mutation command's result. */
    static nlohmann::ordered_json mutationResult(const std::string& message,
                                                 nlohmann::ordered_json resource
                                                 = nullptr);

    /**
     * Returns the names of the sprites and animations that use the given
     * bounding box.
     */
    static std::vector<std::string>
        getBoundingBoxUsers(ResourceImporter::DataModel& dataModel,
                            BoundingBoxID boundingBoxID);
};

} // End namespace ResourceTool
} // End namespace AM
