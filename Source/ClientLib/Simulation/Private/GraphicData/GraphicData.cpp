#include "GraphicData.h"
#include "AssetCache.h"
#include "SpriteID.h"
#include "Config.h"
#include "Paths.h"
#include "Log.h"
#include "nlohmann/json.hpp"

namespace AM
{
namespace Client
{
GraphicData::GraphicData(const nlohmann::json& resourceDataJson,
                         AssetCache& assetCache)
: GraphicDataBase(resourceDataJson)
{
    // Parse the json structure to construct our sprite render data.
    parseJson(resourceDataJson, assetCache);
}

const SpriteRenderData&
    GraphicData::getSpriteRenderData(SpriteID numericID) const
{
    if (!(sprites.isInRange(numericID))) {
        LOG_ERROR("Invalid numeric ID while getting sprite render data: %d",
                  numericID);
    }

    return spriteRenderData[sprites.getIndex(numericID)];
}

const AnimationRenderData&
    GraphicData::getAnimationRenderData(AnimationID numericID) const
{
    if (!(animations.isInRange(numericID))) {
        LOG_ERROR("Invalid numeric ID while getting animation render data: %d",
                  numericID);
    }

    return animationRenderData[animations.getIndex(numericID)];
}

void GraphicData::parseJson(const nlohmann::json& json, AssetCache& assetCache)
{
    // Parse the json and catch any parsing errors.
    try {
        // Size our vectors to run parallel to the base class's sprite and
        // animation stores (index 0 is the null graphic's render data).
        // Note: If a sprite's sheet fails to load, its render data is left
        //       default (the same as the null sprite's).
        spriteRenderData.resize(sprites.getEntryCount());
        animationRenderData.resize(animations.getEntryCount());

        // Parse every sprite sheet in the json.
        std::string texturePath{};
        for (auto& sheetJson : json["spriteSheets"].items()) {
            // Get this sheet's texture.
            texturePath = Paths::TEXTURE_DIR;
            texturePath += "SpriteSheets/";
            texturePath += sheetJson.value()["displayName"].get<std::string>();
            texturePath += ".png";

            TextureHandle texture{};
            texture = assetCache.requestTexture(texturePath,
                                                Config::SPRITE_SCALING_QUALITY);
            if (!texture) {
                // Note: requestTexture will LOG_ERROR if the file isn't found.
                continue;
            }

            // Parse every sprite in this sheet.
            for (auto& spriteJson : sheetJson.value()["sprites"].items()) {
                parseSprite(spriteJson.value(), texturePath, texture);
            }
        }

        // Parse every animation in the json.
        for (auto& animationJson : json["animations"].items()) {
            parseAnimation(animationJson.value());
        }
    } catch (nlohmann::json::type_error& e) {
        LOG_FATAL(
            "Failed to parse sprites and sprite sets in ResourceData.json: %s",
            e.what());
    }
}

void GraphicData::parseSprite(const nlohmann::json& spriteJson,
                              const std::string& spriteSheetRelPath,
                              const TextureHandle& texture)
{
    // Get the numeric identifier.
    SpriteID numericID{spriteJson.at("numericID")};

    // Add the parent sprite sheet's path and texture.
    SpriteRenderData& renderData{spriteRenderData[sprites.getIndex(numericID)]};
    renderData.spriteSheetRelPath = spriteSheetRelPath;
    renderData.texture = texture;

    // Add this sprite's extent within the sprite sheet.
    renderData.textureExtent.x = spriteJson.at("textureExtent").at("x");
    renderData.textureExtent.y = spriteJson.at("textureExtent").at("y");
    renderData.textureExtent.w = spriteJson.at("textureExtent").at("w");
    renderData.textureExtent.h = spriteJson.at("textureExtent").at("h");

    // Add the stage origin.
    renderData.stageOrigin.x = spriteJson.at("stageX");
    renderData.stageOrigin.y = spriteJson.at("stageY");

    // Add the premultiply alpha setting.
    renderData.premultiplyAlpha = spriteJson.at("premultiplyAlpha");
}

void GraphicData::parseAnimation(const nlohmann::json& animationJson)
{
    // Get the numeric identifier.
    AnimationID numericID{animationJson.at("numericID")};

    // Add the entity alignment anchor.
    AnimationRenderData& renderData{
        animationRenderData[animations.getIndex(numericID)]};
    if (animationJson.contains("entityAlignmentAnchor")) {
        renderData.entityAlignmentAnchor
            = {animationJson.at("entityAlignmentAnchor").at("x"),
               animationJson.at("entityAlignmentAnchor").at("y"),
               animationJson.at("entityAlignmentAnchor").at("z")};
    }
}

Vector3
    GraphicData::getRenderAlignmentOffset(EntityGraphicSetID setID,
                                          EntityGraphicType graphicType,
                                          Rotation::Direction direction) const
{
    const EntityGraphicSet& graphicSet{getEntityGraphicSet(setID)};
    if (!(graphicSet.graphics.contains(EntityGraphicType::Idle))) {
        LOG_ERROR("Entity graphic set is missing Idle: %s.",
                  graphicSet.displayName.c_str());
        return {};
    }
    if (!(graphicSet.graphics.contains(graphicType))) {
        LOG_ERROR("Entity graphic set is missing requested type: %s, %u.",
                  graphicSet.displayName.c_str(), graphicType);
        return {};
    }

    // If the requested graphic is a Sprite, return 0 (sprites don't have
    // alignment anchors).
    const auto& graphicArr{graphicSet.graphics.at(graphicType)};
    const GraphicRef& graphicRef{graphicArr.at(direction)};
    if (std::holds_alternative<std::reference_wrapper<const Sprite>>(
            graphicRef)) {
        return {};
    }

    // If the requested Animation doesn't have an alignment anchor, return 0.
    const auto& animation{
        std::get<std::reference_wrapper<const Animation>>(graphicRef)};
    const AnimationRenderData& renderData{
        getAnimationRenderData(animation.get().numericID)};
    if (!(renderData.entityAlignmentAnchor)) {
        return {};
    }

    // Return the difference between the Idle South graphic's bottom center and
    // the requested animation's alignment anchor.
    const auto& idleGraphicArr{graphicSet.graphics.at(EntityGraphicType::Idle)};
    Vector3 idleSouthBottomCenter{idleGraphicArr.at(Rotation::Direction::South)
                                      .getModelBounds()
                                      .getBottomCenterPoint()};
    Vector3 alignmentAnchor{renderData.entityAlignmentAnchor.value()};
    return (idleSouthBottomCenter - alignmentAnchor);
}

} // End namespace Client
} // End namespace AM
