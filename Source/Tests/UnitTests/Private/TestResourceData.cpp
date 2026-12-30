#include "catch2/catch_all.hpp"
#include "ResourceStore.h"
#include "GraphicDataBase.h"
#include "IconDataBase.h"
#include "nlohmann/json.hpp"
#include <SDL3/SDL_stdinc.h>
#include <string>

using namespace AM;

namespace
{
/** Has one of each resource. The numeric IDs all have a gap before them, and
    no two types share an ID, so that mixed up lookups will fail. */
const nlohmann::json RESOURCE_DATA = nlohmann::json::parse(R"({
    "spriteSheets": [{"sprites": [
        {"displayName": "Test Sprite", "numericID": 2,
         "collisionEnabled": false,
         "modelBounds": {"minX": 0, "maxX": 1, "minY": 0, "maxY": 1,
                         "minZ": 0, "maxZ": 1}}]}],
    "animations": [
        {"displayName": "Test Animation", "numericID": 3, "frameCount": 1,
         "fps": 1, "loopStartFrame": 0, "frameNumbers": [0], "spriteIDs": [2],
         "collisionEnabled": false,
         "modelBounds": {"minX": 0, "maxX": 1, "minY": 0, "maxY": 1,
                         "minZ": 0, "maxZ": 1}}],
    "terrain": [{"displayName": "Test Terrain", "numericID": 4,
                 "graphicIDs": [2, 2, 2, 2]}],
    "floors": [{"displayName": "Test Floor", "numericID": 5,
                "graphicIDs": [2, 2, 2, 2, 2, 2, 2, 2]}],
    "walls": [{"displayName": "Test Wall", "numericID": 6,
               "graphicIDs": [2, 2, 2, 2]}],
    "objects": [{"displayName": "Test Object", "numericID": 7,
                 "graphicIDs": [2, 2, 2, 2, 2, 2, 2, 2]}],
    "entities": [{"displayName": "Test Entity", "numericID": 8,
                  "graphicIDTypes": [], "graphicIDValues": []}],
    "iconSheets": [{"icons": [
        {"displayName": "Test Icon", "stringID": "test_icon",
         "numericID": 9}]}]
})");

/**
 * Tests a pair of find functions (string ID and numeric ID).
 *
 * @param find Calls the find function overload that matches the given ID.
 */
template<typename IDType, typename FindFunction>
void testFind(FindFunction find, const std::string& displayName,
              const std::string& stringID, IDType numericID)
{
    INFO("Resource: " << displayName);

    // The resource can be found by its IDs, or its display name.
    const auto* resource{find(numericID)};
    REQUIRE(resource != nullptr);
    CHECK(resource->numericID == numericID);
    CHECK(resource->stringID == stringID);
    CHECK(find(stringID) == resource);
    CHECK(find(displayName) == resource);

    // Unused and out of range IDs aren't found.
    CHECK(find(static_cast<IDType>(1)) == nullptr);
    CHECK(find(static_cast<IDType>(numericID + 1)) == nullptr);
    CHECK(find(static_cast<IDType>(1000)) == nullptr);
    CHECK(find(std::string{"missing"}) == nullptr);
    CHECK(find(std::string{""}) == nullptr);

    // The null resource isn't found.
    CHECK(find(static_cast<IDType>(0)) == nullptr);
    CHECK(find(std::string{"null"}) == nullptr);
}

} // namespace

TEST_CASE("TestResourceStore")
{
    ResourceStore<std::string, Uint16> store{"test"};

    SECTION("Nothing is found before the store is filled")
    {
        CHECK(store.find(0) == nullptr);
        CHECK(store.find(1) == nullptr);
    }

    SECTION("Only real entries are found")
    {
        store.reset("null", 2, 5);
        store.add(5, "five");
        store.add(2, "two");

        REQUIRE(store.find(2) != nullptr);
        CHECK(*(store.find(2)) == "two");
        REQUIRE(store.find(5) != nullptr);
        CHECK(*(store.find(5)) == "five");

        // find() and get() return the same entry.
        CHECK(store.find(2) == &(store.get(2)));

        // Null, unused, and out of range IDs.
        CHECK(store.find(0) == nullptr);
        CHECK(store.find(1) == nullptr);
        CHECK(store.find(3) == nullptr);
        CHECK(store.find(6) == nullptr);
        CHECK(store.find(SDL_MAX_UINT16) == nullptr);
    }
}

TEST_CASE("TestGraphicDataFind")
{
    GraphicDataBase graphicData{RESOURCE_DATA};

    testFind<SpriteID>(
        [&](const auto& id) { return graphicData.findSprite(id); },
        "Test Sprite", "test_sprite", 2);
    testFind<AnimationID>(
        [&](const auto& id) { return graphicData.findAnimation(id); },
        "Test Animation", "test_animation", 3);
    testFind<TerrainGraphicSetID>(
        [&](const auto& id) { return graphicData.findTerrainGraphicSet(id); },
        "Test Terrain", "test_terrain", 4);
    testFind<FloorGraphicSetID>(
        [&](const auto& id) { return graphicData.findFloorGraphicSet(id); },
        "Test Floor", "test_floor", 5);
    testFind<WallGraphicSetID>(
        [&](const auto& id) { return graphicData.findWallGraphicSet(id); },
        "Test Wall", "test_wall", 6);
    testFind<ObjectGraphicSetID>(
        [&](const auto& id) { return graphicData.findObjectGraphicSet(id); },
        "Test Object", "test_object", 7);
    testFind<EntityGraphicSetID>(
        [&](const auto& id) { return graphicData.findEntityGraphicSet(id); },
        "Test Entity", "test_entity", 8);
}

TEST_CASE("TestIconDataFind")
{
    IconDataBase iconData{RESOURCE_DATA};

    testFind<IconID>([&](const auto& id) { return iconData.findIcon(id); },
                     "Test Icon", "test_icon", 9);
}

TEST_CASE("TestGetNullByStringID")
{
    // Saved maps refer to null graphic sets by string ID, so getting them must
    // work (it would abort in debug if it were treated as an error).
    GraphicDataBase graphicData{RESOURCE_DATA};
    CHECK(graphicData.getTerrainGraphicSet("null").numericID
          == NULL_TERRAIN_GRAPHIC_SET_ID);
}
