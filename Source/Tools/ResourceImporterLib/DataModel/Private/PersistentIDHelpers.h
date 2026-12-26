#pragma once

#include "IDPool.h"
#include "nlohmann/json.hpp"
#include <cstddef>
#include <limits>
#include <string>

namespace AM
{
namespace ResourceImporter
{
/**
 * Helpers for resources with persistent numeric IDs.
 *
 * World data (tiles, entities, items) refers to graphic sets and icons by
 * numeric ID. To keep those references valid, these resources:
 *   - Keep their saved IDs when loaded.
 *   - Never reuse a freed ID until every other ID has been used. Their pools
 *     march forward through the whole ID range, and the position is saved in
 *     ResourceData.json's "nextNumericIDs", so it survives a reload.
 *
 * If a removed resource is still referenced, the reference then resolves to
 * the null resource, instead of silently resolving to a newer one.
 */
class PersistentIDHelpers
{
public:
    /**
     * Returns the number of IDs the given ID type can hold, including the null
     * ID. Use this as a persistent ID pool's initial size, so it marches
     * through the whole range before wrapping.
     */
    template<typename IDType>
    static constexpr std::size_t getIDCount()
    {
        return static_cast<std::size_t>(std::numeric_limits<IDType>::max()) + 1;
    }

    /**
     * Reserves a new ID from the given pool.
     *
     * @param typeName The type's name, for error messages, e.g. "entity graphic
     *                 set".
     * @param outID If successful, set to the new ID.
     * @param errorString If unsuccessful, set to an error message.
     * @return true if successful, else false (every ID is in use).
     */
    template<typename IDType>
    static bool reserveNewID(IDPool& idPool, const char* typeName,
                             IDType& outID, std::string& errorString)
    {
        // Note: If every ID is in use, the pool grows past IDType's range. We
        //       reject that ID and restore the pool's position, so the saved
        //       position stays in range.
        unsigned int previousNextID{idPool.getNextMarchID()};
        unsigned int newID{idPool.reserveID()};
        if (newID > std::numeric_limits<IDType>::max()) {
            idPool.freeID(newID);
            idPool.setNextMarchID(previousNextID);
            errorString = std::string{"Can't add another "} + typeName
                          + ": every numeric ID is in use.";
            return false;
        }

        outID = static_cast<IDType>(newID);
        return true;
    }

    /**
     * Reads the given resource JSON's "numericID", validates it, and marks it
     * as reserved in the given pool.
     *
     * @param resourceMap The map of already-loaded resources of this type, used
     *                    to detect duplicate IDs.
     * @param typeName The type's name, for error messages, e.g. "Entity graphic
     *                 set".
     * @param outID If successful, set to the loaded ID.
     * @param errorString If unsuccessful, set to an error message.
     * @return true if the ID was valid and has been reserved, else false.
     */
    template<typename IDType, typename MapType>
    static bool reserveSavedID(const nlohmann::json& resourceJson,
                               const MapType& resourceMap, IDPool& idPool,
                               const char* typeName, IDType& outID,
                               std::string& errorString)
    {
        std::string displayName{
            resourceJson.value("displayName", std::string{"(unnamed)"})};
        const nlohmann::json& idJson{resourceJson.at("numericID")};
        if (!(idJson.is_number_integer())) {
            errorString = std::string{typeName} + " \"" + displayName
                          + "\" has a non-integer numeric ID.";
            return false;
        }

        // Note: We read as a wide type first so that out-of-range values don't
        //       silently wrap.
        long long savedID{idJson.get<long long>()};

        // ID 0 is reserved for the null resource.
        if ((savedID <= 0) || (savedID > std::numeric_limits<IDType>::max())) {
            errorString
                = std::string{typeName} + " \"" + displayName
                  + "\" has an invalid numeric ID: " + std::to_string(savedID);
            return false;
        }

        IDType numericID{static_cast<IDType>(savedID)};
        if (resourceMap.contains(numericID)) {
            errorString = std::string{typeName} + " \"" + displayName
                          + "\" has the same numeric ID as another one: "
                          + std::to_string(savedID);
            return false;
        }

        idPool.markIDAsReserved(numericID);
        outID = numericID;
        return true;
    }

    /**
     * Saves the given pool's next ID to json["nextNumericIDs"][typeKey].
     *
     * @param typeKey The type's key, e.g. "entities".
     */
    static void saveNextID(nlohmann::json& json, const char* typeKey,
                           const IDPool& idPool)
    {
        json[NEXT_IDS_KEY][typeKey] = idPool.getNextMarchID();
    }

    /**
     * If json["nextNumericIDs"][typeKey] is present, validates it and restores
     * it as the given pool's next ID. Call this after loading all of the type's
     * resources.
     *
     * If it isn't present (data saved before it was added), the pool is left
     * marching from just past the highest loaded ID.
     *
     * @param typeKey The type's key, e.g. "entities".
     * @param errorString If unsuccessful, set to an error message.
     * @return true if successful, else false.
     */
    template<typename IDType>
    static bool loadNextID(const nlohmann::json& json, const char* typeKey,
                           IDPool& idPool, std::string& errorString)
    {
        auto nextIDsIt{json.find(NEXT_IDS_KEY)};
        if (nextIDsIt == json.end()) {
            return true;
        }
        auto nextIDIt{nextIDsIt->find(typeKey)};
        if (nextIDIt == nextIDsIt->end()) {
            return true;
        }

        long long nextID{-1};
        if (nextIDIt->is_number_integer()) {
            nextID = nextIDIt->get<long long>();
        }
        if ((nextID <= 0) || (nextID > std::numeric_limits<IDType>::max())) {
            errorString = std::string{"Invalid "} + NEXT_IDS_KEY + " value for "
                          + typeKey + ": " + nextIDIt->dump();
            return false;
        }

        idPool.setNextMarchID(static_cast<unsigned int>(nextID));
        return true;
    }

private:
    /** The key in ResourceData.json that holds each type's next numeric ID. */
    static constexpr const char* NEXT_IDS_KEY{"nextNumericIDs"};
};

} // End namespace ResourceImporter
} // End namespace AM
