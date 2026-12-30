#pragma once

#include "Icon.h"
#include "IconID.h"
#include "ResourceStore.h"
#include "nlohmann/json_fwd.hpp"
#include <span>
#include <unordered_map>
#include <string_view>
#include <string>

namespace AM
{

/**
 * Base class for Client::IconData and WorldServer::IconData.
 * Loads the shared icon data from ResourceData.json into memory and provides
 * an interface for accessing it.
 *
 * Also adds the "Null" icon, for use as a default.
 *
 * The data in this class is immutable. To modify it, edit ResourceData.json
 * using ResourceImporter.
 *
 * Use the get functions when an ID comes from our own code or data, since a
 * missing ID means that something is wrong. Use the find functions when an ID
 * comes from an outside source (e.g. a client request or a script), and handle
 * the case where it doesn't exist.
 */
class IconDataBase
{
public:
    /**
     * Attempts to parse resourceDataJson and load all of the icon data.
     *
     * Errors if resourceDataJson doesn't contain an iconSheets section.
     */
    IconDataBase(const nlohmann::json& resourceDataJson);

    /**
     * Returns the icon with the given string ID.
     * Errors if the given ID doesn't exist.
     */
    const Icon& getIcon(std::string_view stringID) const;

    /**
     * Returns the icon with the given numeric ID.
     * Errors if the given ID doesn't exist.
     */
    const Icon& getIcon(IconID numericID) const;

    /**
     * Returns the icon with the given ID, or nullptr if it doesn't exist.
     * Note: This returns nullptr for the null icon.
     */
    const Icon* findIcon(std::string_view stringID) const;
    const Icon* findIcon(IconID numericID) const;

    /**
     * Returns all of the icons, not including the null icon.
     */
    std::span<const Icon> getAllIcons() const;

protected:
    /**
     * Parses the given json, constructing the icons.
     *
     * @param json  The json to parse. Must be loaded from a valid
     *              ResourceData.json.
     */
    void parseJson(const nlohmann::json& json);

    /**
     * Parses the given icon json and adds the resulting icon to the icons
     * store.

     * @param iconJson  The json to parse. Must be a valid icon section
     *                    from ResourceData.json.
     */
    void parseIcon(const nlohmann::json& iconJson);

    /** The loaded icons, looked up by their numeric IDs. */
    ResourceStore<Icon, IconID> icons;

    /** A map for easily looking up icons by their string ID. */
    std::unordered_map<std::string, const Icon*> iconStringMap;

private:
    /** A scratch buffer used while processing string IDs. */
    mutable std::string workStringID;
};

} // End namespace AM
