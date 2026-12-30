#include "GraphicDataBase.h"
#include "StringHelpers.h"
#include "Paths.h"
#include "Log.h"
#include "AMAssert.h"
#include "nlohmann/json.hpp"
#include <algorithm>
#include <utility>

namespace AM
{

GraphicDataBase::GraphicDataBase(const nlohmann::json& resourceDataJson)
: sprites{"sprite"}
, animations{"animation"}
, terrainGraphicSets{"terrain graphic set"}
, floorGraphicSets{"floor graphic set"}
, wallGraphicSets{"wall graphic set"}
, objectGraphicSets{"object graphic set"}
, entityGraphicSets{"entity graphic set"}
, spriteStringMap{}
, animationStringMap{}
, terrainGraphicSetStringMap{}
, floorGraphicSetStringMap{}
, wallGraphicSetStringMap{}
, objectGraphicSetStringMap{}
, entityGraphicSetStringMap{}
, workStringID{}
{
    // Parse the json structure to construct our sprites and animations.
    parseJson(resourceDataJson);
}

const Sprite& GraphicDataBase::getSprite(std::string_view stringID) const
{
    // Derive string ID in case the user accidentally passed a display name.
    StringHelpers::deriveStringID(stringID, workStringID);

    // Attempt to find the string ID.
    auto it{spriteStringMap.find(workStringID)};
    if (it == spriteStringMap.end()) {
        LOG_ERROR("Failed to find sprite with string ID: {}", workStringID);
        return sprites.getNull();
    }

    return *(it->second);
}

const Sprite& GraphicDataBase::getSprite(SpriteID numericID) const
{
    return sprites.get(numericID);
}

const Animation& GraphicDataBase::getAnimation(std::string_view stringID) const
{
    // Derive string ID in case the user accidentally passed a display name.
    StringHelpers::deriveStringID(stringID, workStringID);

    // Attempt to find the string ID.
    auto it{animationStringMap.find(workStringID)};
    if (it == animationStringMap.end()) {
        LOG_ERROR("Failed to find animation with string ID: {}", workStringID);
        return animations.getNull();
    }

    return *(it->second);
}

const Animation& GraphicDataBase::getAnimation(AnimationID numericID) const
{
    return animations.get(numericID);
}

GraphicRef GraphicDataBase::getGraphic(GraphicID numericID) const
{
    if (isAnimationID(numericID)) {
        AnimationID animationID{toAnimationID(numericID)};
        return {getAnimation(animationID)};
    }
    else {
        SpriteID spriteID{toSpriteID(numericID)};
        return {getSprite(spriteID)};
    }
}

const TerrainGraphicSet&
    GraphicDataBase::getTerrainGraphicSet(std::string_view stringID) const
{
    StringHelpers::deriveStringID(stringID, workStringID);
    auto it{terrainGraphicSetStringMap.find(workStringID)};
    if (it == terrainGraphicSetStringMap.end()) {
        LOG_ERROR("Failed to find graphic set with string ID: {}",
                  workStringID);
        return terrainGraphicSets.getNull();
    }

    return *(it->second);
}

const FloorGraphicSet&
    GraphicDataBase::getFloorGraphicSet(std::string_view stringID) const
{
    // Derive string ID in case the user accidentally passed a display name.
    StringHelpers::deriveStringID(stringID, workStringID);

    auto it{floorGraphicSetStringMap.find(workStringID)};
    if (it == floorGraphicSetStringMap.end()) {
        LOG_ERROR("Failed to find graphic set with string ID: {}",
                  workStringID);
        return floorGraphicSets.getNull();
    }

    return *(it->second);
}

const WallGraphicSet&
    GraphicDataBase::getWallGraphicSet(std::string_view stringID) const
{
    StringHelpers::deriveStringID(stringID, workStringID);
    auto it{wallGraphicSetStringMap.find(workStringID)};
    if (it == wallGraphicSetStringMap.end()) {
        LOG_ERROR("Failed to find graphic set with string ID: {}",
                  workStringID);
        return wallGraphicSets.getNull();
    }

    return *(it->second);
}

const ObjectGraphicSet&
    GraphicDataBase::getObjectGraphicSet(std::string_view stringID) const
{
    StringHelpers::deriveStringID(stringID, workStringID);
    auto it{objectGraphicSetStringMap.find(workStringID)};
    if (it == objectGraphicSetStringMap.end()) {
        LOG_ERROR("Failed to find graphic set with string ID: {}",
                  workStringID);
        return objectGraphicSets.getNull();
    }

    return *(it->second);
}

const EntityGraphicSet&
    GraphicDataBase::getEntityGraphicSet(std::string_view stringID) const
{
    StringHelpers::deriveStringID(stringID, workStringID);
    auto it{entityGraphicSetStringMap.find(workStringID)};
    if (it == entityGraphicSetStringMap.end()) {
        LOG_ERROR("Failed to find graphic set with string ID: {}",
                  workStringID);
        return entityGraphicSets.getNull();
    }

    return *(it->second);
}

const TerrainGraphicSet&
    GraphicDataBase::getTerrainGraphicSet(TerrainGraphicSetID numericID) const
{
    return terrainGraphicSets.get(numericID);
}

const FloorGraphicSet&
    GraphicDataBase::getFloorGraphicSet(FloorGraphicSetID numericID) const
{
    return floorGraphicSets.get(numericID);
}

const WallGraphicSet&
    GraphicDataBase::getWallGraphicSet(WallGraphicSetID numericID) const
{
    return wallGraphicSets.get(numericID);
}

const ObjectGraphicSet&
    GraphicDataBase::getObjectGraphicSet(ObjectGraphicSetID numericID) const
{
    return objectGraphicSets.get(numericID);
}

const EntityGraphicSet&
    GraphicDataBase::getEntityGraphicSet(EntityGraphicSetID numericID) const
{
    return entityGraphicSets.get(numericID);
}

const Sprite* GraphicDataBase::findSprite(std::string_view stringID) const
{
    return findByStringID(spriteStringMap, stringID);
}

const Sprite* GraphicDataBase::findSprite(SpriteID numericID) const
{
    return sprites.find(numericID);
}

const Animation* GraphicDataBase::findAnimation(std::string_view stringID) const
{
    return findByStringID(animationStringMap, stringID);
}

const Animation* GraphicDataBase::findAnimation(AnimationID numericID) const
{
    return animations.find(numericID);
}

const TerrainGraphicSet*
    GraphicDataBase::findTerrainGraphicSet(std::string_view stringID) const
{
    return findByStringID(terrainGraphicSetStringMap, stringID);
}

const FloorGraphicSet*
    GraphicDataBase::findFloorGraphicSet(std::string_view stringID) const
{
    return findByStringID(floorGraphicSetStringMap, stringID);
}

const WallGraphicSet*
    GraphicDataBase::findWallGraphicSet(std::string_view stringID) const
{
    return findByStringID(wallGraphicSetStringMap, stringID);
}

const ObjectGraphicSet*
    GraphicDataBase::findObjectGraphicSet(std::string_view stringID) const
{
    return findByStringID(objectGraphicSetStringMap, stringID);
}

const EntityGraphicSet*
    GraphicDataBase::findEntityGraphicSet(std::string_view stringID) const
{
    return findByStringID(entityGraphicSetStringMap, stringID);
}

const TerrainGraphicSet*
    GraphicDataBase::findTerrainGraphicSet(TerrainGraphicSetID numericID) const
{
    return terrainGraphicSets.find(numericID);
}

const FloorGraphicSet*
    GraphicDataBase::findFloorGraphicSet(FloorGraphicSetID numericID) const
{
    return floorGraphicSets.find(numericID);
}

const WallGraphicSet*
    GraphicDataBase::findWallGraphicSet(WallGraphicSetID numericID) const
{
    return wallGraphicSets.find(numericID);
}

const ObjectGraphicSet*
    GraphicDataBase::findObjectGraphicSet(ObjectGraphicSetID numericID) const
{
    return objectGraphicSets.find(numericID);
}

const EntityGraphicSet*
    GraphicDataBase::findEntityGraphicSet(EntityGraphicSetID numericID) const
{
    return entityGraphicSets.find(numericID);
}

std::span<const Sprite> GraphicDataBase::getAllSprites() const
{
    return sprites.getAll();
}

std::span<const TerrainGraphicSet>
    GraphicDataBase::getAllTerrainGraphicSets() const
{
    return terrainGraphicSets.getAll();
}

std::span<const FloorGraphicSet> GraphicDataBase::getAllFloorGraphicSets() const
{
    return floorGraphicSets.getAll();
}

std::span<const WallGraphicSet> GraphicDataBase::getAllWallGraphicSets() const
{
    return wallGraphicSets.getAll();
}

std::span<const ObjectGraphicSet>
    GraphicDataBase::getAllObjectGraphicSets() const
{
    return objectGraphicSets.getAll();
}

std::span<const EntityGraphicSet>
    GraphicDataBase::getAllEntityGraphicSets() const
{
    return entityGraphicSets.getAll();
}

void GraphicDataBase::parseJson(const nlohmann::json& json)
{
    // Parse the json and catch any parsing errors.
    // Note: Each category is fully added before the next one is parsed, since
    //       later categories hold references into earlier ones (e.g. graphic
    //       sets reference sprites). Each store reserves space for all of its
    //       entries up front, so those references stay valid.
    try {
        // Add every sprite.
        std::size_t spriteCount{0};
        SpriteID maxSpriteID{NULL_SPRITE_ID};
        for (auto& sheetJson : json.at("spriteSheets").items()) {
            auto [sheetSpriteCount, sheetMaxSpriteID]{
                getCountAndMaxID<SpriteID>(sheetJson.value().at("sprites"))};
            spriteCount += sheetSpriteCount;
            maxSpriteID = std::max(maxSpriteID, sheetMaxSpriteID);
        }
        sprites.reset(Sprite("Null", "null", NULL_SPRITE_ID), spriteCount,
                      maxSpriteID);
        for (auto& sheetJson : json.at("spriteSheets").items()) {
            for (auto& spriteJson : sheetJson.value().at("sprites").items()) {
                parseSprite(spriteJson.value());
            }
        }

        // Add every animation.
        const nlohmann::json& animationsJson{json.at("animations")};
        auto [animationCount,
              maxAnimationID]{getCountAndMaxID<AnimationID>(animationsJson)};
        animations.reset(Animation("Null", "null", NULL_ANIMATION_ID),
                         animationCount, maxAnimationID);
        for (auto& animationJson : animationsJson.items()) {
            parseAnimation(animationJson.value());
        }

        // Add each type of graphic set.
        // Note: The null sets need constructAndFillArray() because GraphicRef
        //       has no default constructor (it must always be valid).
        GraphicRef nullSprite{sprites.getNull()};

        const nlohmann::json& terrainJson{json.at("terrain")};
        auto [terrainCount,
              maxTerrainID]{getCountAndMaxID<TerrainGraphicSetID>(terrainJson)};
        terrainGraphicSets.reset(
            TerrainGraphicSet(
                GraphicSet{"Null", "null", NULL_TERRAIN_GRAPHIC_SET_ID},
                constructAndFillArray<Terrain::Height::Count>(nullSprite)),
            terrainCount, maxTerrainID);
        for (auto& graphicSetJson : terrainJson.items()) {
            parseTerrainGraphicSet(graphicSetJson.value());
        }

        const nlohmann::json& floorsJson{json.at("floors")};
        auto [floorCount,
              maxFloorID]{getCountAndMaxID<FloorGraphicSetID>(floorsJson)};
        floorGraphicSets.reset(
            FloorGraphicSet(
                GraphicSet{"Null", "null", NULL_FLOOR_GRAPHIC_SET_ID},
                constructAndFillArray<FloorGraphicSet::VARIATION_COUNT>(
                    nullSprite)),
            floorCount, maxFloorID);
        for (auto& graphicSetJson : floorsJson.items()) {
            parseFloorGraphicSet(graphicSetJson.value());
        }

        const nlohmann::json& wallsJson{json.at("walls")};
        auto [wallCount,
              maxWallID]{getCountAndMaxID<WallGraphicSetID>(wallsJson)};
        wallGraphicSets.reset(
            WallGraphicSet(
                GraphicSet{"Null", "null", NULL_WALL_GRAPHIC_SET_ID},
                constructAndFillArray<Wall::Type::Count>(nullSprite)),
            wallCount, maxWallID);
        for (auto& graphicSetJson : wallsJson.items()) {
            parseWallGraphicSet(graphicSetJson.value());
        }

        const nlohmann::json& objectsJson{json.at("objects")};
        auto [objectCount,
              maxObjectID]{getCountAndMaxID<ObjectGraphicSetID>(objectsJson)};
        objectGraphicSets.reset(
            ObjectGraphicSet(
                GraphicSet{"Null", "null", NULL_OBJECT_GRAPHIC_SET_ID},
                constructAndFillArray<ObjectGraphicSet::VARIATION_COUNT>(
                    nullSprite)),
            objectCount, maxObjectID);
        for (auto& graphicSetJson : objectsJson.items()) {
            parseObjectGraphicSet(graphicSetJson.value());
        }

        const nlohmann::json& entitiesJson{json.at("entities")};
        auto [entityCount,
              maxEntityID]{getCountAndMaxID<EntityGraphicSetID>(entitiesJson)};
        // Note: Code relies on every entity graphic set having an Idle
        //       graphic (e.g. for collision), and ResourceImporter always
        //       adds one, so the null set gets one too. This lets entities
        //       whose graphic set was removed load safely.
        EntityGraphicSet nullEntityGraphicSet(
            GraphicSet{"Null", "null", NULL_ENTITY_GRAPHIC_SET_ID});
        nullEntityGraphicSet.graphics.emplace(
            EntityGraphicType::Idle,
            constructAndFillArray<Rotation::Direction::Count>(nullSprite));
        entityGraphicSets.reset(std::move(nullEntityGraphicSet), entityCount,
                                maxEntityID);
        for (auto& graphicSetJson : entitiesJson.items()) {
            parseEntityGraphicSet(graphicSetJson.value());
        }
    } catch (nlohmann::json::type_error& e) {
        LOG_FATAL(
            "Failed to parse sprites and graphic sets in ResourceData.json: {}",
            e.what());
    }

    // Add everything (including the null entries) to the string ID maps.
    auto addToStringMap{[](auto& stringMap, const auto& store) {
        stringMap.emplace(store.getNull().stringID, &(store.getNull()));
        for (const auto& entry : store.getAll()) {
            stringMap.emplace(entry.stringID, &entry);
        }
    }};
    addToStringMap(spriteStringMap, sprites);
    addToStringMap(animationStringMap, animations);
    addToStringMap(terrainGraphicSetStringMap, terrainGraphicSets);
    addToStringMap(floorGraphicSetStringMap, floorGraphicSets);
    addToStringMap(wallGraphicSetStringMap, wallGraphicSets);
    addToStringMap(objectGraphicSetStringMap, objectGraphicSets);
    addToStringMap(entityGraphicSetStringMap, entityGraphicSets);
}

void GraphicDataBase::parseSprite(const nlohmann::json& spriteJson)
{
    // Add the sprite to the sprites store.
    SpriteID numericID{spriteJson.at("numericID")};
    Sprite& sprite{sprites.add(numericID, Sprite{})};

    // Add the display name and IDs.
    sprite.numericID = numericID;
    sprite.displayName = spriteJson.at("displayName").get<std::string>();
    StringHelpers::deriveStringID(sprite.displayName, sprite.stringID);

    // Add whether the sprite has a bounding box or not.
    sprite.collisionEnabled = spriteJson.at("collisionEnabled");

    // Add the model-space bounds.
    sprite.modelBounds.min.x = spriteJson.at("modelBounds").at("minX");
    sprite.modelBounds.max.x = spriteJson.at("modelBounds").at("maxX");
    sprite.modelBounds.min.y = spriteJson.at("modelBounds").at("minY");
    sprite.modelBounds.max.y = spriteJson.at("modelBounds").at("maxY");
    sprite.modelBounds.min.z = spriteJson.at("modelBounds").at("minZ");
    sprite.modelBounds.max.z = spriteJson.at("modelBounds").at("maxZ");
}

void GraphicDataBase::parseAnimation(const nlohmann::json& animationJson)
{
    // Add the animation to the animations store.
    AnimationID numericID{animationJson.at("numericID")};
    Animation& animation{animations.add(numericID, Animation{})};

    // Add the display name and IDs.
    animation.numericID = numericID;
    animation.displayName = animationJson.at("displayName").get<std::string>();
    StringHelpers::deriveStringID(animation.displayName, animation.stringID);

    // Add the frame count, fps, and loop start frame.
    animation.frameCount = animationJson.at("frameCount");
    animation.fps = animationJson.at("fps");
    animation.loopStartFrame = animationJson.at("loopStartFrame");

    // Add the frames.
    // Note: If the animation is empty, the importer will give it a single
    //       frame with the null sprite. This gets handled the same as any
    //       other sprite by the renderer.
    const auto& frameNumbersJson{animationJson.at("frameNumbers")};
    const auto& spriteIdsJson{animationJson.at("spriteIDs")};
    for (std::size_t i{0}; i < frameNumbersJson.size(); ++i) {
        SpriteID spriteID{spriteIdsJson.at(i).get<SpriteID>()};
        Uint8 frameNumber{frameNumbersJson.at(i).get<Uint8>()};
        const Sprite& sprite{getSprite(spriteID)};
        animation.frames.emplace_back(frameNumber, sprite);
    }

    // Add whether the animation has a bounding box or not.
    animation.collisionEnabled = animationJson.at("collisionEnabled");

    // Add the model-space bounds.
    animation.modelBounds.min.x = animationJson.at("modelBounds").at("minX");
    animation.modelBounds.max.x = animationJson.at("modelBounds").at("maxX");
    animation.modelBounds.min.y = animationJson.at("modelBounds").at("minY");
    animation.modelBounds.max.y = animationJson.at("modelBounds").at("maxY");
    animation.modelBounds.min.z = animationJson.at("modelBounds").at("minZ");
    animation.modelBounds.max.z = animationJson.at("modelBounds").at("maxZ");
}

void GraphicDataBase::parseTerrainGraphicSet(
    const nlohmann::json& graphicSetJson)
{
    // Add a graphic set to the appropriate store.
    // Note: We start from a copy of the null set, since graphic sets with
    //       GraphicRef arrays aren't default-constructible.
    TerrainGraphicSetID numericID{graphicSetJson.at("numericID")};
    TerrainGraphicSet& graphicSet{
        terrainGraphicSets.add(numericID, terrainGraphicSets.getNull())};
    graphicSet.numericID = numericID;
    graphicSet.displayName
        = graphicSetJson.at("displayName").get<std::string>();
    StringHelpers::deriveStringID(graphicSet.displayName, graphicSet.stringID);

    // Add the graphics.
    const nlohmann::json& graphicIDJsonArr{graphicSetJson.at("graphicIDs")};
    if (graphicIDJsonArr.size() != Terrain::Height::Count) {
        LOG_FATAL("Invalid count for terrain graphic set: {}.",
                  graphicSet.displayName);
    }

    std::size_t index{0};
    for (auto& graphicIDJson : graphicIDJsonArr.items()) {
        GraphicID graphicID{graphicIDJson.value().get<GraphicID>()};
        graphicSet.graphics[index] = getGraphic(graphicID);
        index++;
    }
}

void GraphicDataBase::parseFloorGraphicSet(const nlohmann::json& graphicSetJson)
{
    // Add a graphic set to the appropriate store.
    // Note: We start from a copy of the null set, since graphic sets with
    //       GraphicRef arrays aren't default-constructible.
    FloorGraphicSetID numericID{graphicSetJson.at("numericID")};
    FloorGraphicSet& graphicSet{
        floorGraphicSets.add(numericID, floorGraphicSets.getNull())};
    graphicSet.numericID = numericID;
    graphicSet.displayName
        = graphicSetJson.at("displayName").get<std::string>();
    StringHelpers::deriveStringID(graphicSet.displayName, graphicSet.stringID);

    // Add the graphics.
    const nlohmann::json& graphicIDJsonArr{graphicSetJson.at("graphicIDs")};
    if (graphicIDJsonArr.size() != FloorGraphicSet::VARIATION_COUNT) {
        LOG_FATAL("Invalid count for floor graphic set: {}.",
                  graphicSet.displayName);
    }

    std::size_t index{0};
    for (auto& graphicIDJson : graphicIDJsonArr.items()) {
        GraphicID graphicID{graphicIDJson.value().get<GraphicID>()};
        graphicSet.graphics[index] = getGraphic(graphicID);
        index++;
    }
}

void GraphicDataBase::parseWallGraphicSet(const nlohmann::json& graphicSetJson)
{
    // Collect the wall graphics.
    const nlohmann::json& graphicIDJsonArr{graphicSetJson.at("graphicIDs")};
    if (graphicIDJsonArr.size() != Wall::Type::Count) {
        LOG_FATAL("Invalid count for wall graphic set: {}.",
                  graphicSetJson.at("displayName").get<std::string>());
    }

    GraphicRef westGraphic{getGraphic(graphicIDJsonArr[0].get<GraphicID>())};
    GraphicRef northGraphic{getGraphic(graphicIDJsonArr[1].get<GraphicID>())};
    GraphicRef northwestGraphic{
        getGraphic(graphicIDJsonArr[2].get<GraphicID>())};
    GraphicRef northeastGraphic{
        getGraphic(graphicIDJsonArr[3].get<GraphicID>())};

    // Save the graphic set in the appropriate store.
    WallGraphicSetID numericID{graphicSetJson.at("numericID")};
    WallGraphicSet& graphicSet{
        wallGraphicSets.add(numericID, wallGraphicSets.getNull())};
    graphicSet.numericID = numericID;
    graphicSet.displayName
        = graphicSetJson.at("displayName").get<std::string>();
    StringHelpers::deriveStringID(graphicSet.displayName, graphicSet.stringID);
    graphicSet.graphics = std::array<GraphicRef, Wall::Type::Count>{
        westGraphic, northGraphic, northwestGraphic, northeastGraphic};
}

void GraphicDataBase::parseObjectGraphicSet(
    const nlohmann::json& graphicSetJson)
{
    // Add a graphic set to the appropriate store.
    // Note: We start from a copy of the null set, since graphic sets with
    //       GraphicRef arrays aren't default-constructible.
    ObjectGraphicSetID numericID{graphicSetJson.at("numericID")};
    ObjectGraphicSet& graphicSet{
        objectGraphicSets.add(numericID, objectGraphicSets.getNull())};
    graphicSet.numericID = numericID;
    graphicSet.displayName
        = graphicSetJson.at("displayName").get<std::string>();
    StringHelpers::deriveStringID(graphicSet.displayName, graphicSet.stringID);

    // Add the graphics.
    const nlohmann::json& graphicIDJsonArr{graphicSetJson.at("graphicIDs")};
    if (graphicIDJsonArr.size() != ObjectGraphicSet::VARIATION_COUNT) {
        LOG_FATAL("Invalid count for object graphic set: {}.",
                  graphicSet.displayName);
    }

    std::size_t index{0};
    for (auto& graphicIDJson : graphicIDJsonArr.items()) {
        GraphicID graphicID{graphicIDJson.value().get<GraphicID>()};
        graphicSet.graphics[index] = getGraphic(graphicID);
        index++;
    }
}

void GraphicDataBase::parseEntityGraphicSet(
    const nlohmann::json& graphicSetJson)
{
    // Add a graphic set to the appropriate store.
    // Note: We start from a copy of the null set, since graphic sets with
    //       GraphicRef arrays aren't default-constructible.
    EntityGraphicSetID numericID{graphicSetJson.at("numericID")};
    EntityGraphicSet& graphicSet{
        entityGraphicSets.add(numericID, entityGraphicSets.getNull())};
    graphicSet.numericID = numericID;
    graphicSet.displayName
        = graphicSetJson.at("displayName").get<std::string>();
    StringHelpers::deriveStringID(graphicSet.displayName, graphicSet.stringID);

    // Add the graphics.
    const auto& graphicIDTypesJson{graphicSetJson.at("graphicIDTypes")};
    const auto& graphicIDValuesJson{graphicSetJson.at("graphicIDValues")};
    GraphicRef nullSprite{sprites.getNull()};
    for (std::size_t i{0}; i < graphicIDTypesJson.size(); ++i) {
        if (graphicIDValuesJson.at(i).size() != Rotation::Direction::Count) {
            LOG_FATAL("Invalid count for entity graphic set: {}, index: {}.",
                      graphicSet.displayName, i);
        }

        EntityGraphicType graphicType{
            graphicIDTypesJson.at(i).get<EntityGraphicType>()};
        const auto& graphicIDArr{graphicIDValuesJson.at(i)};

        // Init an empty array for this type.
        graphicSet.graphics.emplace(
            graphicType,
            constructAndFillArray<Rotation::Direction::Count>(nullSprite));

        // Fill the array.
        auto& graphicArr{graphicSet.graphics.at(graphicType)};
        for (int j{0}; j < Rotation::Direction::Count; ++j) {
            graphicArr[j] = getGraphic(graphicIDArr.at(j).get<GraphicID>());
        }
    }
}

template<std::size_t N, class T>
std::array<T, N> GraphicDataBase::constructAndFillArray(const T& x) const
{
    // Note: This makes an index sequence of size N, then passes it into the
    //       lambda. The lambda expands the index pack to fill the array's brace
    //       initializer with N copies of x. The indices themselves are unused.
    return [&]<std::size_t... Indices>(std::index_sequence<Indices...>) {
        return std::array<T, N>{(static_cast<void>(Indices), x)...};
    }(std::make_index_sequence<N>());
}

template<typename IDType>
std::pair<std::size_t, IDType> GraphicDataBase::getCountAndMaxID(
    const nlohmann::json& resourcesJson) const
{
    std::size_t count{0};
    IDType maxID{0};
    for (auto& resourceJson : resourcesJson.items()) {
        IDType id{resourceJson.value().at("numericID").get<IDType>()};
        maxID = std::max(maxID, id);
        count++;
    }
    return {count, maxID};
}

template<typename T>
const T* GraphicDataBase::findByStringID(
    const std::unordered_map<std::string, const T*>& stringMap,
    std::string_view stringID) const
{
    // Derive string ID in case the user accidentally passed a display name.
    StringHelpers::deriveStringID(stringID, workStringID);

    // Attempt to find the string ID.
    // Note: The string maps include the null entries, which we don't want to
    //       return.
    auto it{stringMap.find(workStringID)};
    if ((it == stringMap.end()) || (it->second->numericID == 0)) {
        return nullptr;
    }

    return it->second;
}

} // End namespace AM
