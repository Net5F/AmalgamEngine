#include "CastSystem.h"
#include "SimulationContext.h"
#include "Simulation.h"
#include "World.h"
#include "Network.h"
#include "GraphicData.h"
#include "ItemData.h"
#include "CastableData.h"
#include "ClientCastState.h"
#include "CastCooldown.h"
#include "Castable.h"
#include "AVEffects.h"
#include "EnttGroups.h"
#include "ClientGraphicState.h"
#include "GraphicHelpers.h"
#include "AVEntityState.h"
#include "AVEntityHelpers.h"
#include "entt/signal/dispatcher.hpp"

namespace AM
{
namespace Client
{

CastSystem::CastSystem(const SimulationContext& inSimContext)
: simulation{inSimContext.simulation}
, world{inSimContext.simulation.getWorld()}
, network{inSimContext.network}
, graphicData{inSimContext.graphicData}
, castableData{inSimContext.castableData}
, simEventDispatcher{inSimContext.simEventDispatcher}
, castStartedQueue{inSimContext.networkEventDispatcher}
, castFailedQueue{inSimContext.networkEventDispatcher}
, castCooldownInitQueue{inSimContext.networkEventDispatcher}
{
}

void CastSystem::processCasts()
{
    // Process any waiting UI cast requests.
    processUICasts();

    // Process any waiting cast messages.
    while (const CastStarted* castStarted{castStartedQueue.peek()}) {
        handleCastStarted(*castStarted);
        castStartedQueue.pop();
    }

    while (const CastFailed* castFailed{castFailedQueue.peek()}) {
        handleCastFailed(*castFailed);
        castFailedQueue.pop();
    }

    while (const CastCooldownInit* castCooldownInit{
        castCooldownInitQueue.peek()}) {
        handleCastCooldownInit(*castCooldownInit);
        castCooldownInitQueue.pop();
    }

    // Update ongoing casts.
    updateCasts();
}

void CastSystem::processUICasts()
{
    // Note: This setup is a little weird (we pop from CastHelper queue, then
    //       pass the struct to a CastHelper function), but we need the return
    //       type so we can signal failures.

    CastHelper& castHelper{world.castHelper};

    // If the local player just started an instant cast, resolve it now.
    // Note: If we waited for updateCasts(), the cast would still be in
    //       progress when the next queued cast is checked, causing it to fail
    //       with AlreadyCasting (e.g. two keys pressed on the same frame).
    auto startIfInstant{[&]() {
        ClientCastState& castState{
            world.registry.get<ClientCastState>(world.localPlayerEntity)};
        if (castState.castInfo.castable->castTime == 0) {
            startCast(castState);
        }
    }};

    auto& castItemInteractionQueue{castHelper.castItemInteractionQueue};
    for (; !(castItemInteractionQueue.empty());
         castItemInteractionQueue.pop()) {
        const auto& params{castItemInteractionQueue.front()};
        CastFailureType failureType{castHelper.castItemInteraction(params)};
        if (failureType != CastFailureType::None) {
            simEventDispatcher.trigger(CastFailed{
                world.localPlayerEntity, params.interactionType, failureType});
        }
        else {
            startIfInstant();
        }
    }

    auto& castEntityInteractionQueue{castHelper.castEntityInteractionQueue};
    for (; !(castEntityInteractionQueue.empty());
         castEntityInteractionQueue.pop()) {
        const auto& params{castEntityInteractionQueue.front()};
        CastFailureType failureType{castHelper.castEntityInteraction(params)};
        if (failureType != CastFailureType::None) {
            simEventDispatcher.trigger(CastFailed{
                world.localPlayerEntity, params.interactionType, failureType});
        }
        else {
            startIfInstant();
        }
    }

    auto& castSpellQueue{castHelper.castSpellQueue};
    for (; !(castSpellQueue.empty()); castSpellQueue.pop()) {
        const auto& params{castSpellQueue.front()};
        CastFailureType failureType{castHelper.castSpell(params)};
        if (failureType != CastFailureType::None) {
            simEventDispatcher.trigger(CastFailed{
                world.localPlayerEntity, params.interactionType, failureType});
        }
        else {
            startIfInstant();
        }
    }
}

void CastSystem::handleCastStarted(const CastStarted& castStarted)
{
    entt::registry& registry{world.registry};

    // If the given entity doesn't exist, we can't do anything.
    if (!(registry.valid(castStarted.casterEntity))) {
        return;
    }

    // If this entity has an ongoing cast, kill it.
    registry.remove<ClientCastState>(castStarted.casterEntity);

    // Start the cast.
    const Castable* castable{castableData.findCastable(castStarted.castableID)};
    CastInfo castInfo{castable, castStarted.casterEntity, nullptr,
                      castStarted.targetEntity, castStarted.targetPosition};
    registry.emplace<ClientCastState>(castStarted.casterEntity, castInfo,
                                      ClientCastState::State::Casting);
}

void CastSystem::handleCastFailed(const CastFailed& castFailed)
{
    // Try to match the failed cast info with an ongoing cast.
    if (auto* castState{
            world.registry.try_get<ClientCastState>(castFailed.casterEntity)}) {
        if (castState->castInfo.castable->castableID == castFailed.castableID) {
            // If the failure is a type that results in the cast ending,
            // kill the cast.
            if (castFailed.castFailureType != CastFailureType::AlreadyCasting) {
                world.registry.erase<ClientCastState>(castFailed.casterEntity);
            }
        }
    }

    // If this is for the local player, signal it to the UI.
    // Note: We do this even if there's no matching cast. Instant casts with
    //       no "cast complete" graphic end on the tick they start, so their
    //       state is gone by the time the server's failure arrives.
    if (castFailed.casterEntity == world.localPlayerEntity) {
        simEventDispatcher.trigger(castFailed);
    }
}

void CastSystem::handleCastCooldownInit(
    const CastCooldownInit& castCooldownInit)
{
    // Apply the given CastCooldown to the local player.
    // Note: We only receive this message for the local player, never any
    //       other entity.
    // Note: We may be replacing a predicted cooldown by doing this, but the
    //       server-given cooldown will be more accurate anyway.
    world.registry.emplace_or_replace<CastCooldown>(
        world.localPlayerEntity, castCooldownInit.castCooldown);
}

void CastSystem::updateCasts()
{
    auto view{world.registry.view<ClientCastState>()};
    auto movementGroup{EnttGroups::getMovementGroup(world.registry)};
    Uint32 currentTick{simulation.getCurrentTick()};

    // Iterate each entity that is currently casting.
    for (auto [entity, castState] : view.each()) {
        // If this cast is unstarted, start it.
        if (castState.endTick == 0) {
            startCast(castState);
            continue;
        }

        // If the local player has moved, cancel the cast.
        // Note: We don't predict cast failures on replicated entities.
        // Note: The local player always has a PreviousPosition.
        if (entity == world.localPlayerEntity) {
            auto [position, prevPosition]
                = movementGroup.get<Position, PreviousPosition>(entity);
            if (position != prevPosition) {
                cancelCast(castState);
                continue;
            }
        }

        // If the cast has reached its finish time, finish it.
        if ((castState.state == ClientCastState::State::Casting)
            && (currentTick == castState.endTick)) {
            // Note: We only check pre-finish cast validity on the server, to
            //       avoid rejecting casts that may succeed.
            finishCast(castState);
            continue;
        }

        // If the "cast complete" animation has finished, end the cast.
        if ((castState.state == ClientCastState::State::CastComplete)
            && (currentTick == castState.endTick)) {
            world.registry.erase<ClientCastState>(entity);
            continue;
        }
    }
}

void CastSystem::startCast(ClientCastState& castState)
{
    // Note: CastHelper ensures that castState.castInfo.casterEntity is the
    //       same entity that owns castState.

    // If this cast triggers the GCD, track it.
    // Note: If CastCooldown gets created here, its lastUpdateTick will be set
    //       to currentTick.
    // Note: CastCooldown may get created here even if it isn't used. That's
    //       fine, the entity has at least shown the capability to cast things.
    CastInfo& castInfo{castState.castInfo};
    Uint32 currentTick{simulation.getCurrentTick()};
    CastCooldown& castCooldown{world.registry.get_or_emplace<CastCooldown>(
        castInfo.casterEntity, currentTick)};
    if (castInfo.castable->triggersGCD) {
        castCooldown.gcdTicksRemaining
            = SharedConfig::CAST_GLOBAL_COOLDOWN_TICKS;
    }

    // If this is an instant cast, finish it immediately.
    if (castInfo.castable->castTime == 0) {
        finishCast(castState);
    }
    else {
        // Not an instant cast. Set its end tick.
        Uint32 castTimeTicks{static_cast<Uint32>(
            castInfo.castable->castTime / SharedConfig::SIM_TICK_TIMESTEP_S)};
        castState.endTick = currentTick + castTimeTicks;
    }
}

void CastSystem::cancelCast(ClientCastState& castState)
{
    // Reset the GCD.
    CastInfo& castInfo{castState.castInfo};
    CastCooldown& castCooldown{
        world.registry.get<CastCooldown>(castInfo.casterEntity)};
    castCooldown.gcdTicksRemaining = 0;

    // If the caster is the local player, signal the failure to the UI (the
    // server doesn't send failure messages for the local player, since we
    // can detect them ourself).
    if (castInfo.casterEntity == world.localPlayerEntity) {
        simEventDispatcher.trigger(CastFailed{
            castInfo.casterEntity, castState.castInfo.castable->castableID,
            CastFailureType::Movement});
    }

    // Cancel the cast.
    world.registry.erase<ClientCastState>(castInfo.casterEntity);
}

void CastSystem::finishCast(ClientCastState& castState)
{
    // If this castable has a cooldown, track it.
    const CastInfo& castInfo{castState.castInfo};
    if (castInfo.castable->cooldownTime > 0) {
        Uint32 castTimeTicks{
            static_cast<Uint32>(castInfo.castable->cooldownTime
                                / SharedConfig::SIM_TICK_TIMESTEP_S)};

        CastCooldown& castCooldown{
            world.registry.get<CastCooldown>(castInfo.casterEntity)};
        castCooldown.cooldowns.emplace_back(castInfo.castable->castableID,
                                            castTimeTicks);
    }

    // Play any AV effects and create any AV entities.
    playAVEffects(castState.castInfo);

    // If the caster has a valid graphic, mark the cast as complete.
    if (Uint32 castCompleteEndTick{getCastCompleteEndTick(
            castState.castInfo.casterEntity, *(castState.castInfo.castable))}) {
        castState.state = ClientCastState::State::CastComplete;
        castState.endTick = castCompleteEndTick;
    }
    else {
        // No valid graphic, end the cast.
        // Note: castState is invalid after this.
        world.registry.erase<ClientCastState>(castState.castInfo.casterEntity);
    }
}

Uint32 CastSystem::getCastCompleteEndTick(entt::entity entity,
                                          const Castable& castable)
{
    // Check that the Castable has a "cast complete" graphic.
    if (castable.castCompleteGraphicType == EntityGraphicType::NotSet) {
        return 0;
    }

    // Check that the entity has graphics enabled.
    const GraphicState* graphicState{
        world.registry.try_get<GraphicState>(entity)};
    if (!graphicState) {
        return 0;
    }

    // Check that the entity's graphic set has the Castable's "cast complete"
    // graphic type.
    const EntityGraphicSet& graphicSet{
        graphicData.getEntityGraphicSet(graphicState->graphicSetID)};
    auto graphicArrIt{
        graphicSet.graphics.find(castable.castCompleteGraphicType)};
    if (graphicArrIt == graphicSet.graphics.end()) {
        return 0;
    }

    // Check that the graphic array has at least one graphic.
    // Note: We use the first non-null graphic from the array, which may not
    //       match the entity's current direction. We assume that all
    //       directions of this graphic type have the same length, so it
    //       shouldn't matter.
    const GraphicRef* graphic{nullptr};
    for (const GraphicRef& graphicRef : graphicArrIt->second) {
        if (graphicRef.getGraphicID()) {
            graphic = &graphicRef;
            break;
        }
    }
    if (!graphic) {
        return 0;
    }

    // Check that the graphic is an animation (we use the animation's length to
    // know how long to be in the "cast complete" state, so we can't support
    // individual sprites).
    const auto* animation{
        std::get_if<std::reference_wrapper<const Animation>>(graphic)};
    if (!animation) {
        return 0;
    }

    Uint32 castCompleteEndTick{simulation.getCurrentTick()
                               + animation->get().getLengthTicks()};
    return castCompleteEndTick;
}

void CastSystem::playAVEffects(const CastInfo& castInfo)
{
    // If this castable has AV effects, add them to the caster.
    if (!(castInfo.castable->castCompleteVisualEffects.empty())) {
        AVEffects& avEffects{
            world.registry.get_or_emplace<AVEffects>(castInfo.casterEntity)};

        for (const VisualEffect& visualEffect :
             castInfo.castable->castCompleteVisualEffects) {
            avEffects.visualEffects.emplace_back(visualEffect);
        }
    }

    // If this castable spawns AV entities, add them to the A/V registry.
    for (const AVEntity& avEntity : castInfo.castable->castCompleteAVEntities) {
        // If this entity def has no phases, skip it.
        if (avEntity.phases.empty()) {
            continue;
        }
        const AVEntity::Phase& firstPhase{avEntity.phases.at(0)};

        // Get the caster's position.
        std::optional<Position> casterOpt{AVEntityHelpers::getCasterPosition(
            castInfo.casterEntity, world.registry)};
        if (!casterOpt) {
            continue;
        }
        const Position& casterPosition{casterOpt.value()};

        // Determine the target's position.
        std::optional<Position> targetOpt{AVEntityHelpers::getTargetPosition(
            firstPhase.behavior, castInfo.targetEntity,
            static_cast<Position>(castInfo.targetPosition), {}, world.registry,
            true)};
        if (!targetOpt) {
            continue;
        }
        const Position& targetPosition{targetOpt.value()};

        // Determine the A/V entity's desired starting state.
        auto startStateOpt{AVEntityHelpers::getStartState(
            firstPhase.behavior, casterPosition, targetPosition,
            avEntity.startDistance)};
        if (!startStateOpt) {
            continue;
        }
        const auto& [startPosition, desiredGraphicType, desiredGraphicDirection]
            = startStateOpt.value();

        // Get a valid graphic from the graphic set.
        const EntityGraphicSet& graphicSet{
            graphicData.getEntityGraphicSet(firstPhase.graphicSetID)};
        bool isMoving{true};
        auto graphicReturn{GraphicHelpers::getGraphicOrFallback(
            graphicSet, desiredGraphicType, desiredGraphicDirection,
            desiredGraphicType, desiredGraphicDirection, isMoving)};

        AVEntityID newAVEntity{world.avRegistry.create()};
        world.avRegistry.emplace<Position>(newAVEntity, startPosition);
        world.avRegistry.emplace<PreviousPosition>(newAVEntity, startPosition);
        world.avRegistry.emplace<GraphicState>(newAVEntity,
                                               firstPhase.graphicSetID);
        world.avRegistry.emplace<ClientGraphicState>(
            newAVEntity, graphicReturn.type, graphicReturn.direction);
        world.avRegistry.emplace<AVEntityState>(newAVEntity, avEntity,
                                                castInfo.targetEntity,
                                                castInfo.targetPosition);
    }
}

} // End namespace Client
} // End namespace AM
