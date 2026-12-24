#pragma once

#include <memory>
#include <string>

struct SDL_Surface;
struct SDL_Renderer;

namespace AM
{
namespace CliTool
{
class CommandArgs;
}

namespace ResourceImporter
{
class DataModel;
}

namespace ResourceTool
{
/**
 * Holds the resource data that ResourceTool's commands operate on.
 *
 * A session loads ResourceData.json once, lets any number of commands
 * operate on it, then (if every command succeeded) saves it and performs any
 * requested export.
 */
class ResourceSession
{
public:
    ResourceSession();

    ~ResourceSession();

    /**
     * Finds the Resources directory (from --resources, or by searching
     * upwards from the working directory), and loads its ResourceData.json.
     *
     * @throws CliTool::CommandError If the data couldn't be loaded.
     */
    void begin(const CliTool::CommandArgs& globalArgs);

    /**
     * Saves ResourceData.json if it was modified, then exports the sprite
     * sheet images if an export was requested.
     *
     * @throws CliTool::CommandError If saving or exporting failed.
     */
    void end();

    ResourceImporter::DataModel& getDataModel();

    /** Flags that the data was modified and should be saved. */
    void markModified();

    /** Flags that the sprite sheet images should be exported. */
    void requestExport();

private:
    /** The path from a Resources directory to its ResourceData.json. */
    static constexpr const char* RESOURCE_DATA_REL_PATH{
        "Shared/Common/ResourceData.json"};

    /**
     * Returns the Resources directory to use.
     *
     * @throws CliTool::CommandError If it couldn't be found.
     */
    std::string findResourcesDir(const CliTool::CommandArgs& globalArgs) const;

    /** A tiny surface for the software renderer to target. We never render to
        it, it's just required to create the renderer. */
    SDL_Surface* rendererSurface;

    /** A software renderer, used to load images and export sprite sheets
        without needing a window or GPU. */
    SDL_Renderer* renderer;

    std::unique_ptr<ResourceImporter::DataModel> dataModel;

    bool modified;
    bool exportRequested;
};

} // End namespace ResourceTool
} // End namespace AM
