#include "catch2/catch_all.hpp"
#include "EnttObserver.h"
#include "entt/entity/registry.hpp"

using namespace AM;

namespace
{
struct TestComponent {
    int value{0};
};
} // namespace

TEST_CASE("TestEnttObserver")
{
    entt::registry registry{};
    EnttObserver observer{};
    observer.bind(registry);
    observer.on_construct<TestComponent>().on_update<TestComponent>();

    SECTION("Observes each entity once")
    {
        entt::entity entity{registry.create()};
        registry.emplace<TestComponent>(entity);
        registry.patch<TestComponent>(entity);

        REQUIRE(observer.size() == 1);
        REQUIRE(observer.contains(entity));
    }

    SECTION("Replaces a destroyed entity when its index is reused")
    {
        entt::entity otherEntity{registry.create()};
        registry.emplace<TestComponent>(otherEntity);

        entt::entity oldEntity{registry.create()};
        registry.emplace<TestComponent>(oldEntity);
        registry.destroy(oldEntity);

        entt::entity newEntity{registry.create()};
        REQUIRE(entt::to_entity(newEntity) == entt::to_entity(oldEntity));
        REQUIRE(newEntity != oldEntity);
        registry.emplace<TestComponent>(newEntity);

        REQUIRE(observer.size() == 2);
        REQUIRE(observer.contains(newEntity));
        REQUIRE(observer.contains(otherEntity));
        REQUIRE(!(observer.contains(oldEntity)));
    }

    SECTION("Can observe an entity again after being cleared")
    {
        entt::entity entity{registry.create()};
        registry.emplace<TestComponent>(entity);
        observer.clear();
        REQUIRE(observer.empty());

        registry.patch<TestComponent>(entity);
        REQUIRE(observer.size() == 1);
        REQUIRE(observer.contains(entity));
    }
}
