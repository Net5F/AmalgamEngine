#pragma once

#include "Sprite.h"
#include "Animation.h"
#include "GraphicRef.h"
#include "GraphicSets.h"
#include "GraphicID.h"
#include "GraphicSetIDs.h"
#include "ResourceStore.h"
#include "nlohmann/json_fwd.hpp"
#include <array>
#include <cstddef>
#include <span>
#include <unordered_map>
#include <string>
#include <string_view>
#include <utility>

namespace AM
{

/**
 * Base class for Client::GraphicData and WorldServer::GraphicData.
 * Loads the shared graphics data from ResourceData.json into memory and
 * provides an interface for accessing it.
 *
 * The data in this class is immutable. To modify it, edit ResourceData.json
 * using ResourceImporter.
 *
 * Use the get functions when an ID comes from our own code or data, since a
 * missing ID means that something is wrong. Use the find functions when an ID
 * comes from an outside source (e.g. a client request or a script), and handle
 * the case where it doesn't exist.
 */
class GraphicDataBase
{
public:
    /**
     * Attempts to parse resourceDataJson and load all of the sprite data.
     *
     * Errors if resourceDataJson doesn't contain a spriteSheets section.
     */
    GraphicDataBase(const nlohmann::json& resourceDataJson);

    /**
     * Returns the sprite with the given string ID.
     * Errors in debug if the given ID doesn't exist, returns the null sprite
     * in release.
     */
    const Sprite& getSprite(std::string_view stringID) const;

    /**
     * Returns the sprite with the given numeric ID.
     * Errors in debug if the given ID doesn't exist, returns the null sprite
     * in release.
     */
    const Sprite& getSprite(SpriteID numericID) const;

    /**
     * Returns the animation with the given string ID.
     * Errors in debug if the given ID doesn't exist, returns the null
     * animation in release.
     */
    const Animation& getAnimation(std::string_view stringID) const;

    /**
     * Returns the animation with the given numeric ID.
     * Errors in debug if the given ID doesn't exist, returns the null
     * animation in release.
     */
    const Animation& getAnimation(AnimationID numericID) const;

    /**
     * Returns the graphic with the given numeric ID.
     * Errors in debug if the given ID doesn't exist, returns the null
     * graphic in release.
     */
    GraphicRef getGraphic(GraphicID numericID) const;

    /**
     * Returns the graphic set with the given string ID.
     * Errors in debug if the given ID doesn't exist, returns the null set
     * in release.
     */
    const TerrainGraphicSet&
        getTerrainGraphicSet(std::string_view stringID) const;
    const FloorGraphicSet& getFloorGraphicSet(std::string_view stringID) const;
    const WallGraphicSet& getWallGraphicSet(std::string_view stringID) const;
    const ObjectGraphicSet&
        getObjectGraphicSet(std::string_view stringID) const;
    const EntityGraphicSet&
        getEntityGraphicSet(std::string_view stringID) const;

    /**
     * Returns the sprite set with the given numeric ID.
     * Errors if the given ID doesn't exist, returns the null set in release.
     */
    const TerrainGraphicSet&
        getTerrainGraphicSet(TerrainGraphicSetID numericID) const;
    const FloorGraphicSet&
        getFloorGraphicSet(FloorGraphicSetID numericID) const;
    const WallGraphicSet& getWallGraphicSet(WallGraphicSetID numericID) const;
    const ObjectGraphicSet&
        getObjectGraphicSet(ObjectGraphicSetID numericID) const;
    const EntityGraphicSet&
        getEntityGraphicSet(EntityGraphicSetID numericID) const;

    /**
     * Returns the sprite with the given ID, or nullptr if it doesn't exist.
     * Note: This returns nullptr for the null sprite.
     */
    const Sprite* findSprite(std::string_view stringID) const;
    const Sprite* findSprite(SpriteID numericID) const;

    /**
     * Returns the animation with the given ID, or nullptr if it doesn't exist.
     * Note: This returns nullptr for the null animation.
     */
    const Animation* findAnimation(std::string_view stringID) const;
    const Animation* findAnimation(AnimationID numericID) const;

    /**
     * Returns the graphic set with the given string ID, or nullptr if it
     * doesn't exist.
     * Note: This returns nullptr for the null set.
     */
    const TerrainGraphicSet*
        findTerrainGraphicSet(std::string_view stringID) const;
    const FloorGraphicSet* findFloorGraphicSet(std::string_view stringID) const;
    const WallGraphicSet* findWallGraphicSet(std::string_view stringID) const;
    const ObjectGraphicSet*
        findObjectGraphicSet(std::string_view stringID) const;
    const EntityGraphicSet*
        findEntityGraphicSet(std::string_view stringID) const;

    /**
     * Returns the graphic set with the given numeric ID, or nullptr if it
     * doesn't exist.
     * Note: This returns nullptr for the null set.
     */
    const TerrainGraphicSet*
        findTerrainGraphicSet(TerrainGraphicSetID numericID) const;
    const FloorGraphicSet*
        findFloorGraphicSet(FloorGraphicSetID numericID) const;
    const WallGraphicSet* findWallGraphicSet(WallGraphicSetID numericID) const;
    const ObjectGraphicSet*
        findObjectGraphicSet(ObjectGraphicSetID numericID) const;
    const EntityGraphicSet*
        findEntityGraphicSet(EntityGraphicSetID numericID) const;

    /**
     * Returns all of the sprites, not including the null sprite.
     */
    std::span<const Sprite> getAllSprites() const;

    /**
     * Returns all of the graphic sets of a particular type, not including the
     * null set.
     */
    std::span<const TerrainGraphicSet> getAllTerrainGraphicSets() const;
    std::span<const FloorGraphicSet> getAllFloorGraphicSets() const;
    std::span<const WallGraphicSet> getAllWallGraphicSets() const;
    std::span<const ObjectGraphicSet> getAllObjectGraphicSets() const;
    std::span<const EntityGraphicSet> getAllEntityGraphicSets() const;

protected:
    /**
     * Parses the given json, constructing the sprites, animations, and
     * graphic sets.
     *
     * @param json The json to parse. Must be loaded from a valid
     *             ResourceData.json.
     */
    void parseJson(const nlohmann::json& json);

    /**
     * Parses the given sprite json and adds the resulting sprite to the
     * sprites store.

     * @param spriteJson The json to parse. Must be a valid sprite section
     *                   from ResourceData.json.
     */
    void parseSprite(const nlohmann::json& spriteJson);

    /**
     * Parses the given animation json and adds the resulting animation to the
     * animations store.

     * @param animationJson The json to parse. Must be a valid animation section
     *                      from ResourceData.json.
     */
    void parseAnimation(const nlohmann::json& animationJson);

    /**
     * Parses the given graphic set json and adds the resulting graphic set to
     * the appropriate store.
     *
     * @param graphicSetJson The json to parse. Must be a valid graphic set
     *                       section from ResourceData.json, for the appropriate
     *                       set type.
     */
    void parseTerrainGraphicSet(const nlohmann::json& graphicSetJson);
    void parseFloorGraphicSet(const nlohmann::json& graphicSetJson);
    void parseWallGraphicSet(const nlohmann::json& graphicSetJson);
    void parseObjectGraphicSet(const nlohmann::json& graphicSetJson);
    void parseEntityGraphicSet(const nlohmann::json& graphicSetJson);

    /** The loaded sprites, looked up by their numeric IDs. */
    ResourceStore<Sprite, SpriteID> sprites;

    /** The loaded animations, looked up by their numeric IDs. */
    ResourceStore<Animation, AnimationID> animations;

    /** The loaded graphic sets of each type, looked up by the set type's
        numeric IDs. (Each graphic set type has a unique ID space.) */
    ResourceStore<TerrainGraphicSet, TerrainGraphicSetID> terrainGraphicSets;
    ResourceStore<FloorGraphicSet, FloorGraphicSetID> floorGraphicSets;
    ResourceStore<WallGraphicSet, WallGraphicSetID> wallGraphicSets;
    ResourceStore<ObjectGraphicSet, ObjectGraphicSetID> objectGraphicSets;
    ResourceStore<EntityGraphicSet, EntityGraphicSetID> entityGraphicSets;

    /** A map for easily looking up sprites by their string ID. */
    std::unordered_map<std::string, const Sprite*> spriteStringMap;

    /** A map for easily looking up animations by their string ID. */
    std::unordered_map<std::string, const Animation*> animationStringMap;

    /** Maps for easily looking up graphic sets by their string ID. */
    std::unordered_map<std::string, const TerrainGraphicSet*>
        terrainGraphicSetStringMap;
    std::unordered_map<std::string, const FloorGraphicSet*>
        floorGraphicSetStringMap;
    std::unordered_map<std::string, const WallGraphicSet*>
        wallGraphicSetStringMap;
    std::unordered_map<std::string, const ObjectGraphicSet*>
        objectGraphicSetStringMap;
    std::unordered_map<std::string, const EntityGraphicSet*>
        entityGraphicSetStringMap;

private:
    /**
     * Used to fill our non-default-constructible GraphicRef arrays.
     */
    template<std::size_t N, class T>
    std::array<T, N> constructAndFillArray(const T& x) const;

    /**
     * Returns the number of resources in the given json array, and the highest
     * numeric ID among them (0 if there are none).
     */
    template<typename IDType>
    std::pair<std::size_t, IDType>
        getCountAndMaxID(const nlohmann::json& resourcesJson) const;

    /**
     * Returns the resource with the given string ID, or nullptr if it doesn't
     * exist or is the null resource.
     */
    template<typename T>
    const T* findByStringID(
        const std::unordered_map<std::string, const T*>& stringMap,
        std::string_view stringID) const;

    /** A scratch buffer used while processing string IDs. */
    mutable std::string workStringID;
};

} // End namespace AM
