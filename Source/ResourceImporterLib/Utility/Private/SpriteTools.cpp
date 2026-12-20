#include "SpriteTools.h"
#include "DataModel.h"
#include "EditorSpriteSheet.h"
#include "Position.h"
#include "Transforms.h"
#include "Camera.h"
#include "Log.h"
#include <SDL3/SDL_render.h>
#include <SDL3_image/SDL_image.h>

namespace AM
{
namespace ResourceImporter
{
BoundingBox
    SpriteTools::calcSpriteStageWorldExtent(const SDL_FRect& spriteImageExtent,
                                            const SDL_FPoint& stageOrigin)
{
    // There are 3 options for how we could've sized the stage:
    //   1. Clamp max values to stay within the image bounds (would form an
    //      irregular shape in-world).
    //   2. Form a world-space axis-aligned box starting at the origin, make it
    //      as large as possible while never leaving the image bounds.
    //   3. Same as #2, but make it oversized so the whole image (below the
    //      origin) is within the stage.
    // We chose to go with #3, because it lets us use the whole image, and
    // is easier to implement than #1. The downside is that it lets you draw
    // boxes that go outside of the image, but that's easy to avoid if you
    // don't want to.

    // Find the screen-space position of the images bottom corners, relative
    // to the origin.
    SDL_FPoint bottomLeft{-1.f * stageOrigin.x,
                          spriteImageExtent.h - stageOrigin.y};
    SDL_FPoint bottomRight{spriteImageExtent.w - stageOrigin.x,
                           spriteImageExtent.h - stageOrigin.y};

    // Convert the screen-space points to world space.
    Position worldBottomLeft{Transforms::screenToWorldMinimum(bottomLeft, {})};
    Position worldBottomRight{
        Transforms::screenToWorldMinimum(bottomRight, {})};

    // Calculate the stage's extent from the boundary points.
    BoundingBox stageWorldExtent{{0, 0, 0}, {0, 0, 0}};
    stageWorldExtent.max.x = worldBottomRight.x;
    stageWorldExtent.max.y = worldBottomLeft.y;
    // Z must span from the lowest point on the screen (maxX, maxY, 0), to
    // the top of the image.
    float originToMaxY{Transforms::worldToScreen(
                           {worldBottomRight.x, worldBottomLeft.y, 0}, 1.f)
                           .y};
    stageWorldExtent.max.z
        = Transforms::screenYToWorldZ((stageOrigin.y + originToMaxY), 1.0);

    return stageWorldExtent;
}

SDL_Texture* SpriteTools::generateSpriteSheetTexture(
    SDL_Renderer* renderer, const DataModel& dataModel,
    const EditorSpriteSheet& spriteSheet,
    std::vector<std::string>* failedImagePaths)
{
    // Create an empty texture to hold the sprite sheet.
    // Note: We check that ARGB8888 is supported in SpriteModel.
    SDL_Texture* spriteSheetTexture{SDL_CreateTexture(
        renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET,
        spriteSheet.textureWidth, spriteSheet.textureHeight)};
    if (!spriteSheetTexture) {
        return nullptr;
    }

    // Set the blend mode (default is NONE, which causes black backgrounds).
    SDL_SetTextureBlendMode(spriteSheetTexture, SDL_BLENDMODE_BLEND);

    // Set the texture as the render target.
    SDL_Texture* previousRenderTarget{SDL_GetRenderTarget(renderer)};
    SDL_SetRenderTarget(renderer, spriteSheetTexture);

    // Clear the texture to fully transparent (a new texture's contents are
    // undefined).
    Uint8 previousR{}, previousG{}, previousB{}, previousA{};
    SDL_GetRenderDrawColor(renderer, &previousR, &previousG, &previousB,
                           &previousA);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
    SDL_RenderClear(renderer);
    SDL_SetRenderDrawColor(renderer, previousR, previousG, previousB,
                           previousA);

    // Copy all of the sprites into the sprite sheet texture.
    std::string fullImagePath{};
    for (SpriteID spriteID : spriteSheet.spriteIDs) {
        const EditorSprite& sprite{dataModel.spriteModel.getSprite(spriteID)};

        // Load the sprite's texture.
        fullImagePath = dataModel.getWorkingIndividualSpritesDir();
        fullImagePath += sprite.imagePath;
        SDL_Texture* spriteTexture{};
        if (sprite.premultiplyAlpha) {
            spriteTexture = loadAndPremultiplyTexture(renderer, fullImagePath);
        }
        else {
            spriteTexture = IMG_LoadTexture(renderer, fullImagePath.c_str());
        }

        if (!spriteTexture) {
            if (failedImagePaths) {
                failedImagePaths->push_back(fullImagePath);
            }
            else {
                LOG_WARN("Failed to load texture: %s", fullImagePath.c_str());
            }
            continue;
        }

        // Disable blending, so the sprite's pixels are copied exactly as-is.
        SDL_SetTextureBlendMode(spriteTexture, SDL_BLENDMODE_NONE);

        // Copy the sprite into the sheet texture;
        SDL_FRect sourceRect{0, 0, sprite.textureExtent.w,
                             sprite.textureExtent.h};
        SDL_RenderTexture(renderer, spriteTexture, &sourceRect,
                          &(sprite.textureExtent));

        // Clean up the sprite texture.
        SDL_DestroyTexture(spriteTexture);
    }

    // Set the render target back to what it was.
    SDL_SetRenderTarget(renderer, previousRenderTarget);

    return spriteSheetTexture;
}

SDL_Texture*
    SpriteTools::loadAndPremultiplyTexture(SDL_Renderer* renderer,
                                           const std::string& fullImagePath)
{
    // Load the image as a surface so we can manipulate it.
    SDL_Surface* spriteSurface{IMG_Load(fullImagePath.c_str())};
    if (!spriteSurface) {
        return nullptr;
    }

    // If the surface isn't ARGB8888, convert it.
    if (spriteSurface->format != SDL_PIXELFORMAT_ARGB8888) {
        SDL_Surface* newSurface{
            SDL_ConvertSurface(spriteSurface, SDL_PIXELFORMAT_ARGB8888)};
        SDL_DestroySurface(spriteSurface);
        spriteSurface = newSurface;
    }

    // Premultiply the alpha channel into the color channels.
    if (!SDL_PremultiplySurfaceAlpha(spriteSurface, true)) {
        LOG_WARN("Error while premultiplying alpha: %s", SDL_GetError());
    }

    // Turn the surface into a texture and return it.
    SDL_Texture* spriteTexture{
        SDL_CreateTextureFromSurface(renderer, spriteSurface)};
    SDL_DestroySurface(spriteSurface);
    return spriteTexture;
}

} // End namespace ResourceImporter
} // End namespace AM
