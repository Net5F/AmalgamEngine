#pragma once

namespace AM
{
namespace WorldServer
{

/**
 * Tag component for non-player entities that shouldn't be saved to the
 * database.
 *
 * Used for entities that get re-created by something else after a restart
 * (e.g. entities that are created by a spawner).
 *
 * Note: Add this when the entity is created. If the entity has already been
 *       saved, adding this won't remove its saved data.
 *
 * Note: This has no effect on player entities. See PlayerPersistence instead.
 */
struct NotPersisted {
};

} // namespace WorldServer
} // namespace AM
