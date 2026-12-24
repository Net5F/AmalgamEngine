#include "ResourceSession.h"
#include "CommandArgs.h"
#include "CommandError.h"
#include "DataModel.h"
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_surface.h>
#include <filesystem>

namespace AM
{
namespace ResourceTool
{
using CliTool::CommandError;
using CliTool::ErrorKind;

ResourceSession::ResourceSession()
: rendererSurface{nullptr}
, renderer{nullptr}
, dataModel{}
, modified{false}
, exportRequested{false}
{
}

ResourceSession::~ResourceSession()
{
    // Destroy the model before the renderer it uses.
    dataModel.reset();
    if (renderer) {
        SDL_DestroyRenderer(renderer);
    }
    if (rendererSurface) {
        SDL_DestroySurface(rendererSurface);
    }
}

void ResourceSession::begin(const CliTool::CommandArgs& globalArgs)
{
    std::string resourcesDir{findResourcesDir(globalArgs)};

    // Create a software renderer, so we can load and generate textures
    // without a window or GPU.
    rendererSurface = SDL_CreateSurface(1, 1, SDL_PIXELFORMAT_ARGB8888);
    if (rendererSurface) {
        renderer = SDL_CreateSoftwareRenderer(rendererSurface);
    }
    if (!renderer) {
        throw CommandError{ErrorKind::Internal,
                           std::string{"Failed to create software renderer: "}
                               + SDL_GetError()};
    }

    // Load the data.
    dataModel = std::make_unique<ResourceImporter::DataModel>(renderer);
    if (!(dataModel->open(resourcesDir))) {
        throw CommandError{ErrorKind::IO,
                           "Failed to load resources from \"" + resourcesDir
                               + "\": " + dataModel->getErrorString()};
    }
}

void ResourceSession::end()
{
    if (modified && !(dataModel->save())) {
        throw CommandError{ErrorKind::IO, dataModel->getErrorString()};
    }

    if (exportRequested
        && !(dataModel->spriteModel.exportSpriteSheetImages())) {
        throw CommandError{ErrorKind::IO,
                           "Sprite sheet export failed:\n"
                               + dataModel->spriteModel.getErrorString()};
    }
}

ResourceImporter::DataModel& ResourceSession::getDataModel()
{
    return *dataModel;
}

void ResourceSession::markModified()
{
    modified = true;
}

void ResourceSession::requestExport()
{
    exportRequested = true;
}

std::string ResourceSession::findResourcesDir(
    const CliTool::CommandArgs& globalArgs) const
{
    namespace fs = std::filesystem;

    fs::path resourcesDir{};
    if (std::optional<std::string> resourcesOption{
            globalArgs.getOption("resources")}) {
        resourcesDir = fs::absolute(*resourcesOption).lexically_normal();
    }
    else {
        // Search upwards from the working directory for a "Resources"
        // directory that contains a ResourceData.json.
        std::error_code errorCode{};
        fs::path searchDir{fs::current_path(errorCode)};
        while (!(searchDir.empty())) {
            fs::path candidate{searchDir / "Resources"};
            if (fs::exists(candidate / RESOURCE_DATA_REL_PATH, errorCode)) {
                resourcesDir = candidate;
                break;
            }

            if (searchDir == searchDir.parent_path()) {
                break;
            }
            searchDir = searchDir.parent_path();
        }

        if (resourcesDir.empty()) {
            throw CommandError{
                ErrorKind::NotFound,
                "Couldn't find a Resources directory containing "
                    + std::string{RESOURCE_DATA_REL_PATH}
                    + " in the working directory or its parents. Use "
                      "--resources <dir> to specify one."};
        }
    }

    // Remove any trailing separator (DataModel expects the path to end with
    // "Resources").
    std::string resourcesDirString{resourcesDir.generic_string()};
    while (resourcesDirString.ends_with('/')) {
        resourcesDirString.pop_back();
    }

    // Check that the data exists. (DataModel would create a new, empty
    // ResourceData.json, which we never want to do from a tool.)
    if (!(fs::exists(resourcesDir / RESOURCE_DATA_REL_PATH))) {
        throw CommandError{ErrorKind::NotFound,
                           "No " + std::string{RESOURCE_DATA_REL_PATH}
                               + " found in \"" + resourcesDirString + "\"."};
    }
    if (!(resourcesDirString.ends_with("Resources"))) {
        throw CommandError{ErrorKind::Usage,
                           "The resources directory must be named "
                           "\"Resources\": \""
                               + resourcesDirString + "\"."};
    }

    return resourcesDirString;
}

} // End namespace ResourceTool
} // End namespace AM
