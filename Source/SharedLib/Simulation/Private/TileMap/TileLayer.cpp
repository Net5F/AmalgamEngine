#include "TileLayer.h"
#include "GraphicSets.h"
#include "AMAssert.h"

namespace AM
{

GraphicRef TileLayer::getGraphic() const
{
    return getGraphic(type, graphicSet, graphicValue);
}

GraphicRef TileLayer::getGraphic(Type type, const GraphicSet& graphicSet,
                                 Uint8 graphicValue)
{
    // Note: We don't need to check if the slots refer to a non-null
    //       graphic, because the null graphic is fine to return.
    if (type == Type::Terrain) {
        Terrain::Height height{Terrain::getHeight(graphicValue)};
        return static_cast<const TerrainGraphicSet&>(graphicSet)
            .graphics[height];
    }
    else if (type == Type::Floor) {
        return static_cast<const FloorGraphicSet&>(graphicSet)
            .graphics[graphicValue];
    }
    else if (type == Type::Wall) {
        return static_cast<const WallGraphicSet&>(graphicSet)
            .graphics[graphicValue];
    }
    else {
        // Type::Object
        return static_cast<const ObjectGraphicSet&>(graphicSet)
            .graphics[graphicValue];
    }
}

bool TileLayer::isGraphicValueValid(Type type, Uint8 graphicValue)
{
    switch (type) {
        case Type::Terrain: {
            return Terrain::isValid(graphicValue);
        }
        case Type::Floor: {
            return graphicValue < FloorGraphicSet::VARIATION_COUNT;
        }
        case Type::Wall: {
            return graphicValue < Wall::Type::Count;
        }
        case Type::Object: {
            return graphicValue < ObjectGraphicSet::VARIATION_COUNT;
        }
        default: {
            // Invalid layer type.
            return false;
        }
    }
}

} // End namespace AM
