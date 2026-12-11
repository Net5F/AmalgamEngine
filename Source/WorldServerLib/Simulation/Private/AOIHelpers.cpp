#include "AOIHelpers.h"
#include "InRangeInitComponentList.h"
#include "ReplicatedComponent.h"
#include "Position.h"
#include "entt/entity/registry.hpp"
#include "boost/mp11/algorithm.hpp"
#include <type_traits>

namespace AM
{
namespace WorldServer
{

EntityInit::EntityData AOIHelpers::getEntityData(const entt::registry& registry,
                                                 entt::entity entity)
{
    EntityInit::EntityData entityData{entity, registry.get<Position>(entity)};

    // Note: An entity may have no client-relevant components, in which case
    //       it has no list.
    const auto* inRangeInitComponentList{
        registry.try_get<InRangeInitComponentList>(entity)};
    if (!inRangeInitComponentList) {
        return entityData;
    }

    // Add each of the entity's client-relevant components.
    for (Uint8 componentIndex : inRangeInitComponentList->typeIndices) {
        boost::mp11::mp_with_index<boost::mp11::mp_size<ReplicatedComponent>>(
            componentIndex, [&](auto I) {
                using ComponentType
                    = boost::mp11::mp_at_c<ReplicatedComponentTypes, I>;
                if constexpr (std::is_empty_v<ComponentType>) {
                    // Note: Can't registry.get() empty types.
                    entityData.components.push_back(ComponentType{});
                }
                else {
                    entityData.components.push_back(
                        registry.get<ComponentType>(entity));
                }
            });
    }

    return entityData;
}

} // namespace WorldServer
} // namespace AM
