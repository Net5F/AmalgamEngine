#include "IconDataBase.h"
#include "StringTools.h"
#include "Paths.h"
#include "Log.h"
#include "nlohmann/json.hpp"
#include <algorithm>

namespace
{
/** A scratch buffer used while processing string IDs.
    Must be file-local so it can be accessed by const functions. */
std::string workStringID{};
} // namespace

namespace AM
{
IconDataBase::IconDataBase(const nlohmann::json& resourceDataJson)
: icons{}
, iconStringMap{}
{
    // Parse the json structure to construct our icons.
    parseJson(resourceDataJson);
}

const Icon& IconDataBase::getIcon(std::string_view stringID) const
{
    // Derive string ID in case the user accidentally passed a display name.
    StringTools::deriveStringID(stringID, workStringID);

    // Attempt to find the given string ID.
    auto it{iconStringMap.find(workStringID)};
    if (it == iconStringMap.end()) {
        LOG_ERROR("Failed to find icon with string ID: %s",
                  workStringID.c_str());
        return icons.getNull();
    }

    return *(it->second);
}

const Icon& IconDataBase::getIcon(IconID numericID) const
{
    if (!(icons.isKnownID(numericID))) {
        LOG_ERROR("Invalid numeric ID while getting icon: %d", numericID);
    }

    return icons.get(numericID);
}

std::span<const Icon> IconDataBase::getAllIcons() const
{
    return icons.getAll();
}

void IconDataBase::parseJson(const nlohmann::json& json)
{
    // Parse the json and catch any parsing errors.
    try {
        // Count the icons and find the max ID, so the store can reserve space.
        const nlohmann::json& iconSheetsJson{json.at("iconSheets")};
        std::size_t iconCount{0};
        IconID maxIconID{NULL_ICON_ID};
        for (auto& sheetJson : iconSheetsJson.items()) {
            for (auto& iconJson : sheetJson.value().at("icons").items()) {
                IconID iconID{iconJson.value().at("numericID").get<IconID>()};
                maxIconID = std::max(maxIconID, iconID);
                iconCount++;
            }
        }
        icons.reset(Icon("Null", "null", NULL_ICON_ID), iconCount, maxIconID);

        // Iterate every icon sheet and add all of their icons.
        for (auto& sheetJson : iconSheetsJson.items()) {
            for (auto& iconJson : sheetJson.value().at("icons").items()) {
                // Parse the icon's data and add it to our containers.
                parseIcon(iconJson.value());
            }
        }
    } catch (nlohmann::json::type_error& e) {
        LOG_FATAL("Failed to parse icon sheets in ResourceData.json: %s",
                  e.what());
    }

    // Add everything (including the null icon) to the string ID map.
    iconStringMap.emplace(icons.getNull().stringID, &(icons.getNull()));
    for (const Icon& icon : icons.getAll()) {
        iconStringMap.emplace(icon.stringID, &icon);
    }
}

void IconDataBase::parseIcon(const nlohmann::json& iconJson)
{
    // Add the icon to the icons store.
    IconID numericID{iconJson.at("numericID")};
    Icon& icon{icons.add(numericID, Icon{})};

    // Add the display name and IDs.
    icon.numericID = numericID;
    icon.displayName = iconJson.at("displayName").get<std::string>();
    icon.stringID = iconJson.at("stringID").get<std::string>();
}

} // End namespace AM
