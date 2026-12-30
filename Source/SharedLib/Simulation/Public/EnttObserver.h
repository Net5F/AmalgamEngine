#pragma once

#include "entt/fwd.hpp"
#include "entt/entity/registry.hpp"

namespace AM
{
/**
 * The underlying storage for EnttObserver.
 *
 * When an entity is destroyed, its index may be reused by a new entity (with a
 * different version). If that happens before the observer is cleared, the
 * observer will still be holding the old entity. EnTT doesn't support this (it
 * asserts in debug, and corrupts the storage in release), so we replace the old
 * entity with the new one.
 */
class EnttObserverStorage : public entt::storage<void>
{
public:
    using entt::storage<void>::storage;

    /**
     * Adds the given entity, replacing any old entity that has the same index.
     *
     * Note: This hides the base class's emplace(). It gets called by
     *       entt::reactive_mixin when an observed event occurs.
     */
    void emplace(entt::entity entity)
    {
        using Traits = entt::entt_traits<entt::entity>;

        auto currentVersion{current(entity)};
        if (currentVersion != Traits::to_version(entt::tombstone)) {
            erase(Traits::construct(Traits::to_entity(entity), currentVersion));
        }

        entt::storage<void>::emplace(entity);
    }
};

/**
 * A reactive storage that can observe changes to a single component type.
 *
 * To bind:
 *   observer.bind(registry);
 *   observer.on_construct<MyComponent>(); // on_update, on_destroy
 *
 * To view:
 *  for (entt::entity entity : observer) {
 *      // (process things here)
 *  }
 *  observer.clear();
 *
 * Note: Observed entities may have been destroyed since the event occurred. If
 *       a destroyed entity's index was reused by a new entity that was also
 *       observed, only the new entity will be present.
 */
using EnttObserver = entt::reactive_mixin<EnttObserverStorage>;

} // End namespace AM
