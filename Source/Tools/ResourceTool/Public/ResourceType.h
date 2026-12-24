#pragma once

namespace AM
{
namespace ResourceTool
{
/**
 * The types of resource that commands can operate on.
 */
enum class ResourceType {
    SpriteSheet,
    Sprite,
    Animation,
    BoundingBox,
    Terrain,
    Floor,
    Wall,
    Object,
    Entity,
    Icon
};

} // End namespace ResourceTool
} // End namespace AM
