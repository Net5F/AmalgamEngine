#pragma once

#include "Log.h"
#include <vector>
#include <span>
#include <cstddef>
#include <utility>

namespace AM
{
/**
 * Immutable-after-load storage for resources from ResourceData.json (sprites,
 * graphic sets, icons, etc). Resources are looked up by numeric ID, and the
 * IDs may have gaps.
 *
 * Entries are stored contiguously ("dense"), with a null entry at index 0.
 * An ID -> index table ("sparse") maps each ID to its entry's index. Unused
 * and out-of-range IDs map to index 0, so they resolve to the null entry.
 *
 * Lookups are two array indexes, and iterating getAll() only visits real
 * entries, without any filler for unused IDs.
 *
 * Note: References to entries stay valid for as long as the store does,
 *       unless reset() is called. reset() reserves space for every entry up
 *       front, so adding never reallocates.
 *
 * @tparam T The type of resource to store.
 * @tparam IDType The numeric ID type. Also used as the index type, since
 *                there can't be more entries than IDs.
 */
template<typename T, typename IDType>
class ResourceStore
{
public:
    /**
     * Clears the store, then adds the null entry and reserves space for the
     * given number of entries.
     *
     * @param nullEntry The entry to return for unused or invalid IDs.
     * @param entryCount The number of entries that will be added (not
     *                   including the null entry).
     * @param maxID The highest ID that will be added.
     */
    void reset(T nullEntry, std::size_t entryCount, IDType maxID)
    {
        entries.clear();
        entries.reserve(entryCount + 1);
        entries.push_back(std::move(nullEntry));

        indices.assign(static_cast<std::size_t>(maxID) + 1, 0);
    }

    /**
     * Adds the given entry with the given ID.
     *
     * Errors if the ID is null, larger than the maxID given to reset(), or
     * already in use, or if more entries are added than reset() reserved
     * space for.
     *
     * @return A reference to the added entry.
     */
    T& add(IDType id, T entry)
    {
        if ((id == 0) || (id >= indices.size())) {
            LOG_FATAL("Invalid ID while adding entry: %u",
                      static_cast<unsigned int>(id));
        }
        else if (indices[id] != 0) {
            LOG_FATAL("Duplicate ID while adding entry: %u",
                      static_cast<unsigned int>(id));
        }
        else if (entries.size() == entries.capacity()) {
            // Adding would reallocate, invalidating references.
            LOG_FATAL("Added more entries than were reserved.");
        }

        indices[id] = static_cast<IDType>(entries.size());
        return entries.emplace_back(std::move(entry));
    }

    /**
     * Returns true if the given ID is the null ID (0) or belongs to an entry.
     *
     * Use this to catch stale IDs (e.g. referring to a removed resource):
     * get() quietly returns the null entry for them.
     */
    bool isKnownID(IDType id) const
    {
        return ((id == 0) || (getIndex(id) != 0));
    }

    /**
     * Returns the index of the entry with the given ID, or 0 (the null
     * entry's index) if the ID is unused or out of range.
     *
     * Useful for storing additional data in a parallel vector (see
     * getEntryCount()).
     */
    std::size_t getIndex(IDType id) const
    {
        return ((id < indices.size()) ? indices[id] : 0);
    }

    /**
     * Returns the entry with the given ID, or the null entry if the ID is
     * unused or out of range.
     */
    const T& get(IDType id) const { return entries[getIndex(id)]; }

    /**
     * Returns the null entry.
     */
    const T& getNull() const { return entries[0]; }

    /**
     * Returns all of the real entries (not including the null entry), in the
     * order they were added.
     */
    std::span<const T> getAll() const
    {
        if (entries.empty()) {
            return {};
        }
        return std::span<const T>{entries}.subspan(1);
    }

    /**
     * Returns the number of entries, including the null entry. A vector of
     * this size can be indexed in parallel using getIndex().
     */
    std::size_t getEntryCount() const { return entries.size(); }

private:
    /** The entries, with the null entry at index 0. */
    std::vector<T> entries;

    /** Maps each ID to its entry's index in entries. Unused IDs map to 0. */
    std::vector<IDType> indices;
};

} // End namespace AM
