#pragma once

#include "BoundingBox.h"
#include <SDL3/SDL_rect.h>
#include <string>
#include <vector>

struct SDL_Texture;
struct SDL_Renderer;

namespace AM
{
namespace ResourceImporter
{
class DataModel;
struct EditorSpriteSheet;

/**
 * Helper functions for working with sprite images.
 */
class SpriteHelpers
{
public:
    /**
     * Calculates the world-space stage for the given sprite image.
     * The stage's origin will align with the given screen-space origin.
     *
     * Note: spriteImageExtent and stageOrigin should be the native values,
     *       without any scaling.
     */
    static BoundingBox
        calcSpriteStageWorldExtent(const SDL_FRect& spriteImageExtent,
                                   const SDL_FPoint& stageOrigin);

    /**
     * Generates a sprite sheet texture containing all of the sheet's sprites,
     * placed at their current textureExtents.
     *
     * Any renderer may be used, including a software renderer (e.g. for
     * headless use). The sprites are copied without blending or scaling, so
     * the result is the same on every renderer.
     *
     * If a sprite's image fails to load, its area is left empty and the
     * remaining sprites are still copied.
     *
     * @param renderer The renderer to create the texture with.
     * @param failedImagePaths If non-null, the full path of each sprite image
     *                         that failed to load is added to this vector.
     *                         If null, each failure is logged as a warning
     *                         instead.
     * @return The generated texture, or nullptr if it couldn't be created
     *         (e.g. the sheet has no sprites). The caller is responsible for
     *         destroying it.
     */
    static SDL_Texture* generateSpriteSheetTexture(
        SDL_Renderer* renderer, const DataModel& dataModel,
        const EditorSpriteSheet& spriteSheet,
        std::vector<std::string>* failedImagePaths = nullptr);

private:
    /**
     * Attempts to load the image at the given path. If successful,
     * premultiplies its alpha and returns it.
     *
     * Note: The given image must have straight-multiplied alpha. If it's
     *       already premultiplied, this will do it again.
     *
     * @return A valid texture if successful, else nullptr (loading failed).
     */
    static SDL_Texture*
        loadAndPremultiplyTexture(SDL_Renderer* renderer,
                                  const std::string& fullImagePath);
};

} // End namespace ResourceImporter
} // End namespace AM
