#include "ResourceCommands.h"
#include "ResourceSession.h"
#include "ResourceTypeHelpers.h"
#include "ResourceJsonConverter.h"
#include "CliTool.h"
#include "OutputFormatter.h"
#include "DataModel.h"
#include "GraphicSets.h"
#include "DisplayStrings.h"
#include <algorithm>

namespace AM
{
namespace ResourceTool
{
using namespace ResourceImporter;
using CliTool::CommandArgs;
using CliTool::CommandDef;
using CliTool::CommandError;
using CliTool::ErrorKind;

void ResourceCommands::registerAll(CliTool::CliTool& tool,
                                   ResourceSession& session)
{
    tool.addGlobalOption(
        {"resources", "dir",
         "The project's Resources directory. Defaults to the first "
         "\"Resources\" directory containing Shared/Common/ResourceData.json "
         "in the working directory or its parents."});

    tool.addCommand(listCommand(session));
    tool.addCommand(showCommand(session));
    tool.addCommand(addEntityCommand(session));
    tool.addCommand(setEntitySlotCommand(session));
    tool.addCommand(addBoundingBoxCommand(session));
    tool.addCommand(setSpriteBoundsCommand(session));
    tool.addCommand(renameCommand(session));
    tool.addCommand(removeCommand(session));
    tool.addCommand(exportCommand(session));
}

CommandDef ResourceCommands::listCommand(ResourceSession& session)
{
    return {
        .name{"list"},
        .summary{"List all resources of the given type."},
        .description{"Types: " + ResourceTypeHelpers::getTypeNameList()
                     + "\nWith --json, each resource includes all of its "
                       "fields (the same as \"show\")."},
        .positionals{{"type", "The type of resource to list."}},
        .handler{[&session](const CommandArgs& args) -> nlohmann::ordered_json {
            ResourceType type{
                ResourceTypeHelpers::parseResourceType(args.get("type"))};
            return {{"type", ResourceTypeHelpers::getTypeName(type)},
                    {"resources", ResourceJsonConverter::getAll(
                                      session.getDataModel(), type)}};
        }},
        .formatText{formatList}};
}

CommandDef ResourceCommands::showCommand(ResourceSession& session)
{
    return {
        .name{"show"},
        .summary{"Show all fields of the named resource."},
        .description{"Types: " + ResourceTypeHelpers::getTypeNameList()},
        .positionals{{"type", "The resource's type."},
                     {"name", "The resource's name."}},
        .handler{[&session](const CommandArgs& args) -> nlohmann::ordered_json {
            ResourceType type{
                ResourceTypeHelpers::parseResourceType(args.get("type"))};
            return ResourceJsonConverter::get(session.getDataModel(), type,
                                              args.get("name"));
        }}};
}

CommandDef ResourceCommands::addEntityCommand(ResourceSession& session)
{
    return {
        .name{"add-entity"},
        .summary{"Add an empty entity graphic set."},
        .description{"Use set-entity-slot to add graphics to it. Entities use "
                     "their graphic set's Idle South graphic for their "
                     "collision bounds."},
        .positionals{{"name", "The new graphic set's name."}},
        .handler{[&session](const CommandArgs& args) -> nlohmann::ordered_json {
            DataModel& dataModel{session.getDataModel()};
            const std::string& name{args.get("name")};
            requireNonEmptyName(name);
            requireNameIsFree(dataModel, ResourceType::Entity, name);

            EntityGraphicSetModel& model{dataModel.entityGraphicSetModel};
            EntityGraphicSetID newID{model.addEntity()};
            if (!newID) {
                throw CommandError{ErrorKind::Invalid, model.getErrorString()};
            }

            model.setEntityDisplayName(newID, name);
            session.markModified();

            return mutationResult(
                "Added entity graphic set " + quote(name) + ".",
                ResourceJsonConverter::get(dataModel, ResourceType::Entity,
                                           name));
        }}};
}

CommandDef ResourceCommands::setEntitySlotCommand(ResourceSession& session)
{
    return {
        .name{"set-entity-slot"},
        .summary{"Set (or clear) one graphic in an entity graphic set."},
        .description{
            "Graphic types: "
            + ResourceTypeHelpers::getEntityGraphicTypeNameList()
            + "\nDirections: South, SouthWest, West, NorthWest, North, "
              "NorthEast, East, SouthEast (or S, SW, W, NW, N, NE, E, SE).\n"
              "The graphic is a sprite or animation name. If a sprite and an "
              "animation share the name, prefix it with \"sprite:\" or "
              "\"animation:\". Use \"none\" to clear the slot."},
        .positionals{{"entity", "The entity graphic set's name."},
                     {"graphicType", "The graphic type, e.g. Idle."},
                     {"direction", "The direction, e.g. South."},
                     {"graphic", "The sprite or animation to use, or none."}},
        .handler{[&session](const CommandArgs& args) -> nlohmann::ordered_json {
            DataModel& dataModel{session.getDataModel()};
            const std::string& entityName{args.get("entity")};
            const EditorEntityGraphicSet& graphicSet{
                require(dataModel.entityGraphicSetModel.getEntity(entityName),
                        ResourceType::Entity, entityName)};
            EntityGraphicType graphicType{
                ResourceTypeHelpers::parseEntityGraphicType(
                    args.get("graphicType"))};
            Rotation::Direction direction{
                ResourceTypeHelpers::parseDirection(args.get("direction"))};
            GraphicID graphicID{resolveGraphic(dataModel, args.get("graphic"))};

            dataModel.entityGraphicSetModel.setEntitySlot(
                graphicSet.numericID, graphicType, direction, graphicID);
            session.markModified();

            std::string slotName{
                DisplayStrings::get(graphicType) + " "
                + std::string{
                    ResourceTypeHelpers::getDirectionName(direction)}};
            std::string message{
                graphicID
                    ? ("Set " + quote(entityName) + " " + slotName + " to "
                       + dataModel.getGraphic(graphicID).getDisplayName() + ".")
                    : ("Cleared " + quote(entityName) + " " + slotName + ".")};
            return mutationResult(
                message, ResourceJsonConverter::get(
                             dataModel, ResourceType::Entity, entityName));
        }}};
}

CommandDef ResourceCommands::addBoundingBoxCommand(ResourceSession& session)
{
    return {
        .name{"add-bounding-box"},
        .summary{"Add a named bounding box, for graphics to share."},
        .description{"Bounds are in model space, in world units (a tile is "
                     "32x32). Each min must be <= its max."},
        .positionals{{"name", "The new bounding box's name."},
                     {"minX", ""},
                     {"minY", ""},
                     {"minZ", ""},
                     {"maxX", ""},
                     {"maxY", ""},
                     {"maxZ", ""}},
        .handler{[&session](const CommandArgs& args) -> nlohmann::ordered_json {
            DataModel& dataModel{session.getDataModel()};
            const std::string& name{args.get("name")};
            requireNonEmptyName(name);
            requireNameIsFree(dataModel, ResourceType::BoundingBox, name);

            BoundingBox bounds{{args.getFloat("minX"), args.getFloat("minY"),
                                args.getFloat("minZ")},
                               {args.getFloat("maxX"), args.getFloat("maxY"),
                                args.getFloat("maxZ")}};
            if ((bounds.min.x > bounds.max.x) || (bounds.min.y > bounds.max.y)
                || (bounds.min.z > bounds.max.z)) {
                throw CommandError{ErrorKind::Invalid,
                                   "Each min must be <= its max."};
            }

            dataModel.boundingBoxModel.addOrUpdateBoundingBox(name, bounds);
            session.markModified();

            return mutationResult(
                "Added bounding box " + quote(name) + ".",
                ResourceJsonConverter::get(dataModel, ResourceType::BoundingBox,
                                           name));
        }}};
}

CommandDef ResourceCommands::setSpriteBoundsCommand(ResourceSession& session)
{
    return {
        .name{"set-sprite-bounds"},
        .summary{"Set a sprite to use a named bounding box."},
        .positionals{{"sprite", "The sprite's name."},
                     {"boundingBox", "The bounding box's name."}},
        .handler{[&session](const CommandArgs& args) -> nlohmann::ordered_json {
            DataModel& dataModel{session.getDataModel()};
            const std::string& spriteName{args.get("sprite")};
            const std::string& boundingBoxName{args.get("boundingBox")};
            const EditorSprite& sprite{
                require(dataModel.spriteModel.getSprite(spriteName),
                        ResourceType::Sprite, spriteName)};
            const EditorBoundingBox& boundingBox{require(
                dataModel.boundingBoxModel.getBoundingBox(boundingBoxName),
                ResourceType::BoundingBox, boundingBoxName)};

            dataModel.spriteModel.setSpriteModelBoundsID(sprite.numericID,
                                                         boundingBox.numericID);
            session.markModified();

            return mutationResult(
                "Set sprite " + quote(spriteName) + " to use bounding box "
                    + quote(boundingBoxName) + ".",
                ResourceJsonConverter::get(dataModel, ResourceType::Sprite,
                                           spriteName));
        }}};
}

CommandDef ResourceCommands::renameCommand(ResourceSession& session)
{
    return {
        .name{"rename"},
        .summary{"Rename a resource."},
        .description{
            "Supported types: sprite-sheets, bounding-boxes, terrain, floors, "
            "walls, objects, entities, icons. (Sprite and animation names "
            "come from their image file names.)\nRenaming a sprite sheet "
            "changes its exported image's file name. "
            + std::string{EXPORT_REMINDER}},
        .positionals{{"type", "The resource's type."},
                     {"name", "The resource's current name."},
                     {"newName", "The resource's new name."}},
        .handler{[&session](const CommandArgs& args) -> nlohmann::ordered_json {
            DataModel& dataModel{session.getDataModel()};
            ResourceType type{
                ResourceTypeHelpers::parseResourceType(args.get("type"))};
            const std::string& name{args.get("name")};
            const std::string& newName{args.get("newName")};
            if ((type == ResourceType::Sprite)
                || (type == ResourceType::Animation)) {
                throw CommandError{
                    ErrorKind::Invalid,
                    "Sprite and animation names come from their image file "
                    "names, so they can't be renamed."};
            }
            requireNonEmptyName(newName);
            int id{requireResourceID(dataModel, type, name)};
            if (newName == name) {
                return mutationResult("Name unchanged.");
            }
            requireNameIsFree(dataModel, type, newName);

            switch (type) {
                case ResourceType::SpriteSheet:
                    dataModel.spriteModel.setSpriteSheetDisplayName(
                        static_cast<SpriteSheetID>(id), newName);
                    break;
                case ResourceType::BoundingBox:
                    dataModel.boundingBoxModel.setBoundingBoxDisplayName(
                        static_cast<BoundingBoxID>(id), newName);
                    break;
                case ResourceType::Terrain:
                    dataModel.graphicSetModel.setGraphicSetDisplayName(
                        GraphicSet::Type::Terrain, static_cast<Uint16>(id),
                        newName);
                    break;
                case ResourceType::Floor:
                    dataModel.graphicSetModel.setGraphicSetDisplayName(
                        GraphicSet::Type::Floor, static_cast<Uint16>(id),
                        newName);
                    break;
                case ResourceType::Wall:
                    dataModel.graphicSetModel.setGraphicSetDisplayName(
                        GraphicSet::Type::Wall, static_cast<Uint16>(id),
                        newName);
                    break;
                case ResourceType::Object:
                    dataModel.graphicSetModel.setGraphicSetDisplayName(
                        GraphicSet::Type::Object, static_cast<Uint16>(id),
                        newName);
                    break;
                case ResourceType::Entity:
                    dataModel.entityGraphicSetModel.setEntityDisplayName(
                        static_cast<EntityGraphicSetID>(id), newName);
                    break;
                case ResourceType::Icon:
                    dataModel.iconModel.setIconDisplayName(
                        static_cast<IconID>(id), newName);
                    break;
                default:
                    break;
            }
            session.markModified();

            std::string message{
                "Renamed "
                + std::string{ResourceTypeHelpers::getTypeDisplayName(type)}
                + " " + quote(name) + " to " + quote(newName) + "."};
            if (type == ResourceType::SpriteSheet) {
                message += " " + std::string{EXPORT_REMINDER};
            }
            return mutationResult(
                message, ResourceJsonConverter::get(dataModel, type, newName));
        }}};
}

CommandDef ResourceCommands::removeCommand(ResourceSession& session)
{
    return {
        .name{"remove"},
        .summary{"Remove a resource."},
        .description{
            "Supported types: sprite-sheets, sprites, bounding-boxes, "
            "terrain, floors, walls, objects, entities. (Animations are "
            "managed automatically from sprite names. Icons are removed with "
            "their icon sheet, which isn't supported yet.)\n"
            "Removing a sprite sheet also removes its sprites. Removed "
            "sprites/animations are cleared from any graphic sets that use "
            "them. Sprites/animations that use a removed bounding box are "
            "switched to custom bounds with the same values.\n"
            "Numeric IDs are never reused (until every ID has been used), so "
            "anything in the world that still uses a removed graphic set won't "
            "switch to a different one. In release builds, it will show "
            "nothing. Debug builds will stop with an error.\n"
            "Removing sprites or sprite sheets changes the sheet layout. "
            + std::string{EXPORT_REMINDER}},
        .positionals{{"type", "The resource's type."},
                     {"name", "The resource's name."}},
        .handler{[&session](const CommandArgs& args) -> nlohmann::ordered_json {
            DataModel& dataModel{session.getDataModel()};
            ResourceType type{
                ResourceTypeHelpers::parseResourceType(args.get("type"))};
            const std::string& name{args.get("name")};
            if ((type == ResourceType::Animation)
                || (type == ResourceType::Icon)) {
                throw CommandError{
                    ErrorKind::Invalid,
                    "Removing "
                        + std::string{ResourceTypeHelpers::getTypeName(type)}
                        + " isn't supported. Run \"help remove\" for details."};
            }
            int id{requireResourceID(dataModel, type, name)};

            std::string message{
                "Removed "
                + std::string{ResourceTypeHelpers::getTypeDisplayName(type)}
                + " " + quote(name) + "."};
            switch (type) {
                case ResourceType::SpriteSheet: {
                    std::size_t spriteCount{
                        dataModel.spriteModel
                            .getSpriteSheet(static_cast<SpriteSheetID>(id))
                            .spriteIDs.size()};
                    dataModel.spriteModel.remSpriteSheet(
                        static_cast<SpriteSheetID>(id));
                    message = "Removed sprite sheet " + quote(name)
                              + " and its " + std::to_string(spriteCount)
                              + " sprite(s). " + EXPORT_REMINDER;
                    break;
                }
                case ResourceType::Sprite:
                    dataModel.spriteModel.remSprite(static_cast<SpriteID>(id));
                    message += " " + std::string{EXPORT_REMINDER};
                    break;
                case ResourceType::BoundingBox: {
                    // Note: The model switches any users to custom bounds.
                    std::vector<std::string> users{getBoundingBoxUsers(
                        dataModel, static_cast<BoundingBoxID>(id))};
                    dataModel.boundingBoxModel.remBoundingBox(
                        static_cast<BoundingBoxID>(id));
                    if (!(users.empty())) {
                        std::string userList{};
                        for (const std::string& user : users) {
                            userList += (userList.empty() ? "" : ", ") + user;
                        }
                        message += " These now use custom bounds with the "
                                   "same values: "
                                   + userList + ".";
                    }
                    break;
                }
                case ResourceType::Terrain:
                    dataModel.graphicSetModel.remTerrain(
                        static_cast<TerrainGraphicSetID>(id));
                    break;
                case ResourceType::Floor:
                    dataModel.graphicSetModel.remFloor(
                        static_cast<FloorGraphicSetID>(id));
                    break;
                case ResourceType::Wall:
                    dataModel.graphicSetModel.remWall(
                        static_cast<WallGraphicSetID>(id));
                    break;
                case ResourceType::Object:
                    dataModel.graphicSetModel.remObject(
                        static_cast<ObjectGraphicSetID>(id));
                    break;
                case ResourceType::Entity:
                    dataModel.entityGraphicSetModel.remEntity(
                        static_cast<EntityGraphicSetID>(id));
                    break;
                default:
                    break;
            }
            session.markModified();

            bool isGraphicSet{(type == ResourceType::Terrain)
                              || (type == ResourceType::Floor)
                              || (type == ResourceType::Wall)
                              || (type == ResourceType::Object)
                              || (type == ResourceType::Entity)};
            if (isGraphicSet) {
                message += " Anything in the world that still uses it (ID "
                           + std::to_string(id)
                           + ") will show nothing in release builds, and will "
                             "stop debug builds with an error.";
            }

            return mutationResult(message);
        }}};
}

CommandDef ResourceCommands::exportCommand(ResourceSession& session)
{
    return {.name{"export"},
            .summary{"Export the sprite sheet images."},
            .description{
                "Replaces every file in the SpriteSheets directory with "
                "freshly generated sheet images. The export happens after "
                "all other commands (and the save) succeed, so in a batch it "
                "reflects every change in the batch."},
            .handler{[&session](const CommandArgs&) -> nlohmann::ordered_json {
                session.requestExport();
                return mutationResult("Exporting sprite sheet images.");
            }}};
}

std::string ResourceCommands::formatList(const nlohmann::ordered_json& result)
{
    using TableColumn = CliTool::OutputFormatter::TableColumn;
    ResourceType type{ResourceTypeHelpers::parseResourceType(
        result.at("type").get<std::string>())};
    nlohmann::ordered_json rows = result.at("resources");

    std::vector<TableColumn> columns{{"name", "Name"}, {"numericID", "ID"}};
    switch (type) {
        case ResourceType::SpriteSheet:
            columns.insert(columns.end(), {{"textureWidth", "Width"},
                                           {"textureHeight", "Height"},
                                           {"spriteCount", "Sprites"}});
            break;
        case ResourceType::Sprite:
            columns.insert(columns.end(), {{"sheet", "Sheet"},
                                           {"collisionEnabled", "Collision"},
                                           {"boundingBox", "Bounding Box"}});
            break;
        case ResourceType::Animation:
            columns.insert(columns.end(), {{"frameCount", "Frames"},
                                           {"fps", "FPS"},
                                           {"collisionEnabled", "Collision"},
                                           {"boundingBox", "Bounding Box"}});
            break;
        case ResourceType::BoundingBox:
            columns.insert(columns.end(), {{"bounds", "Bounds"}});
            break;
        case ResourceType::Entity:
            // Summarize which graphic types the set has.
            for (nlohmann::ordered_json& row : rows) {
                nlohmann::ordered_json graphicTypes
                    = nlohmann::ordered_json::array();
                for (const auto& [graphicType, directions] :
                     row["graphics"].items()) {
                    graphicTypes.push_back(graphicType);
                }
                row["graphicTypes"] = graphicTypes;
            }
            columns.insert(columns.end(), {{"graphicTypes", "Graphic Types"}});
            break;
        case ResourceType::Icon:
            columns.insert(columns.end(), {{"sheet", "Sheet"}});
            break;
        default:
            break;
    }

    return CliTool::OutputFormatter::formatTable(rows, columns);
}

std::string ResourceCommands::quote(std::string_view text)
{
    return "\"" + std::string{text} + "\"";
}

std::string ResourceCommands::withArticle(ResourceType type)
{
    std::string_view displayName{ResourceTypeHelpers::getTypeDisplayName(type)};
    bool startsWithVowel{std::string_view{"aeiou"}.contains(displayName[0])};
    return (startsWithVowel ? "an " : "a ") + std::string{displayName};
}

template<typename T>
const T& ResourceCommands::require(const T* resource, ResourceType type,
                                   std::string_view name)
{
    if (!resource) {
        throw CommandError{
            ErrorKind::NotFound,
            "No " + std::string{ResourceTypeHelpers::getTypeDisplayName(type)}
                + " named " + quote(name) + "."};
    }
    return *resource;
}

bool ResourceCommands::findResourceID(DataModel& dataModel, ResourceType type,
                                      std::string_view name, int& outID)
{
    auto setID = [&](const auto* resource) {
        if (resource) {
            outID = static_cast<int>(resource->numericID);
            return true;
        }
        return false;
    };

    switch (type) {
        case ResourceType::SpriteSheet:
            return setID(dataModel.spriteModel.getSpriteSheet(name));
        case ResourceType::Sprite:
            return setID(dataModel.spriteModel.getSprite(name));
        case ResourceType::Animation:
            return setID(dataModel.animationModel.getAnimation(name));
        case ResourceType::BoundingBox:
            return setID(dataModel.boundingBoxModel.getBoundingBox(name));
        case ResourceType::Terrain:
            return setID(dataModel.graphicSetModel.getTerrain(name));
        case ResourceType::Floor:
            return setID(dataModel.graphicSetModel.getFloor(name));
        case ResourceType::Wall:
            return setID(dataModel.graphicSetModel.getWall(name));
        case ResourceType::Object:
            return setID(dataModel.graphicSetModel.getObject(name));
        case ResourceType::Entity:
            return setID(dataModel.entityGraphicSetModel.getEntity(name));
        case ResourceType::Icon:
            return setID(dataModel.iconModel.getIcon(name));
    }
    return false;
}

int ResourceCommands::requireResourceID(DataModel& dataModel, ResourceType type,
                                        std::string_view name)
{
    int id{};
    if (!findResourceID(dataModel, type, name, id)) {
        throw CommandError{
            ErrorKind::NotFound,
            "No " + std::string{ResourceTypeHelpers::getTypeDisplayName(type)}
                + " named " + quote(name) + "."};
    }
    return id;
}

GraphicID ResourceCommands::resolveGraphic(DataModel& dataModel,
                                           std::string_view graphicArg)
{
    if (graphicArg == "none") {
        return NULL_GRAPHIC_ID;
    }

    // If a prefix was given, only check that type.
    if (graphicArg.starts_with("sprite:")) {
        std::string_view name{graphicArg.substr(7)};
        return toGraphicID(require(dataModel.spriteModel.getSprite(name),
                                   ResourceType::Sprite, name)
                               .numericID);
    }
    if (graphicArg.starts_with("animation:")) {
        std::string_view name{graphicArg.substr(10)};
        return toGraphicID(require(dataModel.animationModel.getAnimation(name),
                                   ResourceType::Animation, name)
                               .numericID);
    }

    // Check both types.
    const EditorSprite* sprite{dataModel.spriteModel.getSprite(graphicArg)};
    const EditorAnimation* animation{
        dataModel.animationModel.getAnimation(graphicArg)};
    if (sprite && animation) {
        throw CommandError{
            ErrorKind::Conflict,
            "Both a sprite and an animation are named " + quote(graphicArg)
                + ". Use \"sprite:" + std::string{graphicArg}
                + "\" or \"animation:" + std::string{graphicArg} + "\"."};
    }
    if (sprite) {
        return toGraphicID(sprite->numericID);
    }
    if (animation) {
        return toGraphicID(animation->numericID);
    }

    throw CommandError{ErrorKind::NotFound, "No sprite or animation named "
                                                + quote(graphicArg) + "."};
}

void ResourceCommands::requireNameIsFree(DataModel& dataModel,
                                         ResourceType type,
                                         std::string_view name)
{
    int id{};
    if (findResourceID(dataModel, type, name, id)) {
        throw CommandError{ErrorKind::Conflict,
                           "There's already " + withArticle(type) + " named "
                               + quote(name) + "."};
    }
}

void ResourceCommands::requireNonEmptyName(std::string_view name)
{
    if (name.empty()) {
        throw CommandError{ErrorKind::Usage, "Names can't be empty."};
    }
}

nlohmann::ordered_json
    ResourceCommands::mutationResult(const std::string& message,
                                     nlohmann::ordered_json resource)
{
    nlohmann::ordered_json result{{"message", message}};
    if (!(resource.is_null())) {
        result[RESOURCE_KEY] = std::move(resource);
    }
    return result;
}

std::vector<std::string>
    ResourceCommands::getBoundingBoxUsers(DataModel& dataModel,
                                          BoundingBoxID boundingBoxID)
{
    std::vector<std::string> users{};
    for (const auto& [id, sprite] : dataModel.spriteModel.getSpriteMap()) {
        if (sprite.modelBoundsID == boundingBoxID) {
            users.push_back("sprite " + quote(sprite.displayName));
        }
    }
    for (const auto& [id, animation] :
         dataModel.animationModel.getAnimationMap()) {
        if (animation.modelBoundsID == boundingBoxID) {
            users.push_back("animation " + quote(animation.displayName));
        }
    }
    return users;
}

} // End namespace ResourceTool
} // End namespace AM
