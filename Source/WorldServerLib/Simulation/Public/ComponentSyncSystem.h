#pragma once

#include "ComponentUpdate.h"
#include "EnttObserver.h"
#include <unordered_map>

namespace AM
{
namespace WorldServer
{
struct SimulationContext;
class Simulation;
class World;
class Network;
class GraphicData;

/**
 * This system is the backing logic for the observed component type lists,
 * e.g. EngineObserveBroadcastComponentTypes.h.
 *
 * When an observed component is updated, sends an update message to the
 * appropriate clients.
 */
class ComponentSyncSystem
{
public:
    ComponentSyncSystem(const SimulationContext& inSimContext);

    /**
     * Sends updates for any observed components that were modified.
     */
    void sendUpdates();

private:
    void sendSelfUpdates();

    void sendInRangeUpdates();

    /**
     * Adds constructed or destroyed components from the given list to
     * componentUpdateMap.
     *
     * @tparam PlayersOnly If true, components on non-player entities are
     *                     skipped. Self updates need this, since they're sent
     *                     to the entity's own client.
     */
    template<typename ComponentTypeList, bool PlayersOnly>
    void addConstructDestroyComponents(auto& constructObservers,
                                       auto& destroyObservers);

    /**
     * Adds updated components from the given list to componentUpdateMap.
     *
     * @tparam PlayersOnly See addConstructDestroyComponents().
     */
    template<typename ComponentTypeList, bool PlayersOnly>
    void addUpdateComponents(auto& updateObservers);

    /**
     * For each entity that a client was just attached to, replaces its
     * ComponentUpdate with all of its current self-init components.
     *
     * Normally, self components only get sent when they change. When a client
     * takes over an entity that's already in the world (e.g. if they log back
     * in before their old entity is removed), it needs the full state.
     */
    void addAttachedClientComponents();

    /** Used to get the current tick. */
    Simulation& simulation;
    /** Used for fetching component data. */
    World& world;
    /** Used for sending updates to clients. */
    Network& network;
    /** Used to update Collision components when GraphicState is updated. */
    GraphicData& graphicData;

    /** Observes ClientSimData construction, so we know when a client gets
        attached to an entity. */
    EnttObserver clientAttachedObserver;

    // Note: Check the top of the cpp file for file-local types and variables.
    //       We keep some templated code there to reduce compile times.

    // Note: To optimize, we could store indices into a vector<ComponentUpdate>.
    //       Then we could re-use the vectors instead of re-allocating.
    /** Maps entityID -> a ComponentUpdate message containing that entity's
        data. We iterate the observers to detect changes, so this map lets us
        iteratively build the update messages component-by-component. */
    std::unordered_map<entt::entity, ComponentUpdate> componentUpdateMap;
};

} // namespace WorldServer
} // namespace AM
