#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/GoldenTraceReferenceScene-rationale.md

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>

#include "glm/geometric.hpp"
#include "glm/vec2.hpp"
#include "glm/vec3.hpp"

#include "GoldenTraceScenario.h"
#include "GoldenTraceScene.h"
#include "../Attacks/Projectile/ProjectileGoldenFields.h"
#include "../Attacks/Radial/RadialGoldenFields.h"

#include "OGSimulation/OGAssert.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
#include "OGBrawler/BrawlerMotionMatching.h"
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/BrawlerRingoutSimulation.h"
#include "OGBrawler/Attacks/Radial/DAttackDirectionClassifier.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/InputSequence/GameMotions.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"

namespace goldenTraceReferenceScene
{

inline constexpr float kMotionDeadzone = 0.15f;
inline constexpr float kSqrtHalf = 0.70710678f;
inline constexpr float kCos15 = 0.96592583f;
inline constexpr float kSin15 = 0.25881905f;

constexpr glm::vec3 leftOf(const glm::vec3& aim)
{
    return glm::vec3(simFrame::kUp.y * aim.z - simFrame::kUp.z * aim.y, simFrame::kUp.z * aim.x - simFrame::kUp.x * aim.z,
        simFrame::kUp.x * aim.y - simFrame::kUp.y * aim.x);
}

constexpr glm::vec3 aimRelative(const glm::vec3& aim, float cosine, float sine)
{
    const glm::vec3 left = leftOf(aim);
    return glm::vec3(cosine * aim.x + sine * left.x, cosine * aim.y + sine * left.y, cosine * aim.z + sine * left.z);
}

constexpr glm::vec3 backOf(const glm::vec3& aim) { return aimRelative(aim, -1.f, 0.f); }
constexpr glm::vec3 downBackOf(const glm::vec3& aim) { return aimRelative(aim, -kSqrtHalf, kSqrtHalf); }
constexpr glm::vec3 downOf(const glm::vec3& aim) { return aimRelative(aim, 0.f, 1.f); }
constexpr glm::vec3 upOf(const glm::vec3& aim) { return aimRelative(aim, 0.f, -1.f); }
constexpr glm::vec3 backTurnedLeftOf(const glm::vec3& aim) { return aimRelative(aim, -kCos15, kSin15); }
constexpr glm::vec3 backTurnedRightOf(const glm::vec3& aim) { return aimRelative(aim, -kCos15, -kSin15); }

struct ScriptRow
{
    unsigned int characterId = 0u;
    uint32_t firstTick = 0u;
    uint32_t lastTick = 0u;
    glm::vec3 aim = glm::vec3(0.f);
    glm::vec3 move = glm::vec3(0.f);
    bool attackLeft = false;
    bool attackRight = false;
    bool holdGuard = false;
};

inline std::optional<ScriptRow> rowAt(std::span<const ScriptRow> script, unsigned int characterId, uint32_t tick)
{
    std::optional<ScriptRow> found;
    for (const ScriptRow& row : script)
    {
        if (row.characterId == characterId && tick >= row.firstTick && tick <= row.lastTick)
        {
            OG_CHECK(!found.has_value(), "goldenTraceReferenceScene::rowAt: two script rows cover the same character and tick");
            found = row;
        }
    }
    return found;
}

inline simulatableBrawler::PlayerInput unmatchedInputAt(std::span<const ScriptRow> script, unsigned int characterId, uint32_t tick)
{
    const std::optional<ScriptRow> row = rowAt(script, characterId, tick);
    OG_CHECK(row.has_value(), "goldenTraceReferenceScene::unmatchedInputAt: every character needs a script row on every scene tick");
    simulatableBrawler::PlayerInput input = simulatableBrawler::getZeroPlayerInput();
    input.aimDirection = row->aim;
    input.attackLeft = row->attackLeft;
    input.attackRight = row->attackRight;
    const bool moving = glm::dot(row->move, row->move) > 0.f;
    input.moveStick = moving ? glm::vec2(1.f, 0.f) : glm::vec2(0.f);
    input.moveDirectionWorld = row->move;
    input.triggeredActionId = inputSequence::kNoMatch;
    input.flags = row->holdGuard ? brawlerMovementSimulation::kInputFlagHoldGuard : uint8_t(0u);
    return input;
}

class ScriptHistory
{
public:
    ScriptHistory(std::span<const ScriptRow> script, unsigned int characterId, uint32_t currentTick)
        : m_currentTick(currentTick)
    {
        for (uint32_t back = 1u; back <= kDepth; ++back)
        {
            if (back < currentTick)
                m_inputs[back - 1u] = unmatchedInputAt(script, characterId, currentTick - back);
        }
    }

    const simulatableBrawler::PlayerInput* at(uint32_t tick) const
    {
        if (tick >= m_currentTick || tick == 0u || m_currentTick - tick > kDepth)
            return nullptr;
        return &m_inputs[m_currentTick - tick - 1u];
    }

private:
    static constexpr uint32_t kDepth = inputSequence::kHistoryWindowFrames + 1u;
    uint32_t m_currentTick = 0u;
    std::array<simulatableBrawler::PlayerInput, kDepth> m_inputs{};
};

inline simulatableBrawler::PlayerInput scriptedInputAt(std::span<const ScriptRow> script, unsigned int characterId, uint32_t tick)
{
    simulatableBrawler::PlayerInput input = unmatchedInputAt(script, characterId, tick);
    const simulatableBrawler::ContinuousInputFields fields{ input.aimDirection, input.moveStick, input.moveDirectionWorld };
    input.triggeredActionId = simulatableBrawler::resolveTriggeredActionId(ScriptHistory(script, characterId, tick), tick, fields,
        input.attackLeft, input.attackRight, kMotionDeadzone, brawlerAttack::gameMotions());
    return input;
}

inline uint32_t ticksNotCoveredOnce(std::span<const ScriptRow> script, std::span<const goldenTraceScene::Character> characters,
    uint32_t ticks)
{
    uint32_t notOnce = 0u;
    for (const goldenTraceScene::Character& character : characters)
    {
        for (uint32_t tick = 1u; tick <= ticks; ++tick)
        {
            uint32_t rows = 0u;
            for (const ScriptRow& row : script)
                rows += row.characterId == character.id && tick >= row.firstTick && tick <= row.lastTick ? 1u : 0u;
            notOnce += rows == 1u ? 0u : 1u;
        }
    }
    return notOnce;
}

inline dAttackMachineSimulation::PlayerInputView machineViewOf(const simulatableBrawler::PlayerInput& input)
{
    return dAttackMachineSimulation::PlayerInputView::from(input);
}

struct Events
{
    uint32_t attackButtonTicks = 0;
    uint32_t actionIdTicks = 0;
    uint32_t heldProjectilePressTicks = 0;
    uint32_t swingPressTicks = 0;

    uint32_t floorWalkTicks = 0;
    uint32_t rampTicks = 0;
    uint32_t plateauTicks = 0;
    uint32_t frozenTicks = 0;
    uint32_t deaths = 0;
    uint32_t respawns = 0;

    std::array<uint32_t, 5> swingStarts{};
    uint32_t followUpChains = 0;
    uint32_t dualPressRestarts = 0;
    uint32_t dualPressQueues = 0;
    uint32_t meleeHits = 0;
    uint32_t meleeGuardBlocks = 0;

    uint32_t hadoukenLaunches = 0;
    uint32_t hadoukenRepeats = 0;
    uint32_t motionInputHadoukens = 0;
    uint32_t heldShortcutHadoukens = 0;
    uint32_t projectileSpawns = 0;
    uint32_t mostProjectilesAlive = 0;
    uint32_t projectileHits = 0;
    uint32_t projectileBlocks = 0;
    uint32_t projectileCancels = 0;
    uint32_t cancelledPairs = 0;

    uint32_t hadoukensRightAfterASwing = 0;
    uint32_t heldProjectilePressesDeferringAFollowUp = 0;
    uint32_t sameTickSwingAndProjectileHits = 0;
    uint32_t projectileHitsOnAFlinchingTarget = 0;
    uint32_t projectileHitsTakingTheOnFlinchRow = 0;

    uint32_t swingStartsTotal() const
    {
        uint32_t total = 0;
        for (const uint32_t count : swingStarts)
            total += count;
        return total;
    }
};

inline void printEvents(const char* scene, const Events& e)
{
    std::printf("[ReferenceScene.events] scene=%s attackButtonTicks=%u actionIdTicks=%u heldProjectilePressTicks=%u swingPressTicks=%u "
                "floorWalkTicks=%u rampTicks=%u plateauTicks=%u frozenTicks=%u deaths=%u respawns=%u "
                "swingStarts(0,1,2,3,4)=(%u,%u,%u,%u,%u) followUpChains=%u dualPressRestarts=%u dualPressQueues=%u meleeHits=%u "
                "meleeGuardBlocks=%u hadoukenLaunches=%u hadoukenRepeats=%u motionInputHadoukens=%u heldShortcutHadoukens=%u "
                "projectileSpawns=%u mostProjectilesAlive=%u projectileHits=%u projectileBlocks=%u projectileCancels=%u "
                "cancelledPairs=%u hadoukensRightAfterASwing=%u heldProjectilePressesDeferringAFollowUp=%u "
                "sameTickSwingAndProjectileHits=%u projectileHitsOnAFlinchingTarget=%u projectileHitsTakingTheOnFlinchRow=%u\n",
        scene, e.attackButtonTicks, e.actionIdTicks, e.heldProjectilePressTicks, e.swingPressTicks, e.floorWalkTicks, e.rampTicks,
        e.plateauTicks, e.frozenTicks, e.deaths, e.respawns, e.swingStarts[0], e.swingStarts[1], e.swingStarts[2], e.swingStarts[3],
        e.swingStarts[4], e.followUpChains, e.dualPressRestarts, e.dualPressQueues, e.meleeHits, e.meleeGuardBlocks, e.hadoukenLaunches,
        e.hadoukenRepeats, e.motionInputHadoukens, e.heldShortcutHadoukens, e.projectileSpawns, e.mostProjectilesAlive,
        e.projectileHits, e.projectileBlocks, e.projectileCancels, e.cancelledPairs, e.hadoukensRightAfterASwing,
        e.heldProjectilePressesDeferringAFollowUp, e.sameTickSwingAndProjectileHits, e.projectileHitsOnAFlinchingTarget,
        e.projectileHitsTakingTheOnFlinchRow);
}

template <goldenTraceScene::Scenario ScenarioT>
using ObservedScene = goldenTraceScene::Scene<ScenarioT, radialGolden::RadialGoldenFields, projectileGolden::ProjectileGoldenFields>;

struct CharacterSnapshot
{
    dAttackMachineSimulation::State machine;
    dAttackRadialSimulation::State radial;
    dAttackRadialSimulation::InitialConditions radialIc;
    brawlerProjectileSimulation::State projectiles;
    uint8_t ringoutFlags = 0u;
    radialGolden::RadialGoldenFields::Log radialLog;
    projectileGolden::ProjectileGoldenFields::Log projectileLog;
};

template <goldenTraceScene::Scenario ScenarioT>
CharacterSnapshot snapshotOf(const ObservedScene<ScenarioT>& scene, unsigned int id)
{
    const auto& state = scene.storage.template get<SimulatableBrawler>(id).getAllState().getState();
    return CharacterSnapshot{ state.template get<dAttackMachineSimulation::State>(), state.template get<dAttackRadialSimulation::State>(),
        state.template get<dAttackRadialSimulation::InitialConditions>(), state.template get<brawlerProjectileSimulation::State>(),
        state.template get<brawlerRingout::State>().flags, scene.template logOf<radialGolden::RadialGoldenFields>(id),
        scene.template logOf<projectileGolden::ProjectileGoldenFields>(id) };
}

inline uint32_t supportOf(uint8_t flags)
{
    return (static_cast<uint32_t>(flags) & brawlerMovementSimulation::kFlagSupportMask) >> brawlerMovementSimulation::kFlagSupportShift;
}

struct Note
{
    std::string text;
    void add(const goldenTraceScene::Character& character, const std::string& what) { text += std::string(" ") + character.prefix + what; }
};

struct NoTickPrinter
{
    template <typename SceneT>
    void operator()(uint32_t, const SceneT&, const std::string&) const
    {
    }
};

template <goldenTraceScene::Scenario ScenarioT, typename OnTick = NoTickPrinter>
Events observe(OnTick&& onTick = NoTickPrinter{})
{
    using goldenTraceScenario::kRampFoot;
    using goldenTraceScenario::kRampTop;
    using goldenTraceScenario::kStepEdge;
    constexpr float kWalkSpeedFloor = 0.5f;
    constexpr uint32_t kRightAfterTicks = 2u;
    constexpr uint32_t kSupported = static_cast<uint32_t>(brawlerMovementSimulation::SupportState::Supported);

    ObservedScene<ScenarioT> scene(std::nullopt, 1.f);
    Events events;
    std::unordered_map<unsigned int, uint32_t> lastSwingEnd;

    for (uint32_t tick = 1u; tick <= ScenarioT::kScenarioTicks; ++tick)
    {
        std::map<unsigned int, CharacterSnapshot> before;
        for (const goldenTraceScene::Character& character : ScenarioT::characters())
            before.emplace(character.id, snapshotOf(scene, character.id));

        scene.step(tick);

        Note note;
        std::map<uint32_t, uint32_t> meleeHitsOn;
        std::map<uint32_t, uint32_t> projectileHitsOn;
        uint32_t alive = 0;
        uint32_t cancelsThisTick = 0;
        std::map<unsigned int, bool> cancelledBy;
        for (const goldenTraceScene::Character& character : ScenarioT::characters())
        {
            const unsigned int id = character.id;
            const CharacterSnapshot& was = before.at(id);
            const CharacterSnapshot now = snapshotOf(scene, id);
            const simulatableBrawler::PlayerInput input = ScenarioT::inputAt(id, tick);
            const dAttackMachineSimulation::PlayerInputView view = machineViewOf(input);
            const auto& all = scene.storage.template get<SimulatableBrawler>(id).getAllState();
            const auto& inbound = all.getDerivedState().template get<brawlerHitRouting::derivedState::InboundHit>();
            const auto& movement = all.getState().template get<brawlerMovementSimulation::State>();
            const auto& capsule = brawlerMovementSimulation::PhysicsDeclaration::bodyStateOf(movement);

            const bool button = view.attackLeft || view.attackRight;
            events.attackButtonTicks += button ? 1u : 0u;
            events.actionIdTicks += view.triggeredActionId != inputSequence::kNoMatch ? 1u : 0u;
            events.heldProjectilePressTicks += dAttackMachineSimulation::wantsHeldProjectile(view) ? 1u : 0u;
            events.swingPressTicks += button && !dAttackMachineSimulation::wantsProjectile(view) ? 1u : 0u;

            const bool supported = supportOf(movement.flags) == kSupported;
            const float forward = simFrame::forwardRight(capsule.position).x;
            const float sideways = simFrame::forwardRight(capsule.position).y;
            if (supported)
            {
                const bool onRampFootprint = std::abs(sideways) < goldenTraceScenario::kRampHalfExtents.x;
                const bool onRamp = onRampFootprint && forward > kRampFoot && forward < kRampTop;
                const bool onPlateau = onRampFootprint && forward >= kRampTop && forward <= kStepEdge;
                const glm::vec2 planarVelocity = simFrame::forwardRight(movement.velocity);
                if (!onRampFootprint && glm::length(planarVelocity) > kWalkSpeedFloor)
                    ++events.floorWalkTicks;
                events.rampTicks += onRamp ? 1u : 0u;
                events.plateauTicks += onPlateau ? 1u : 0u;
            }
            events.frozenTicks += (movement.flags & brawlerMovementSimulation::kFlagFrozen) != 0u ? 1u : 0u;

            const bool wasDead = (was.ringoutFlags & brawlerRingout::kFlagDead) != 0u;
            const bool isDead = (now.ringoutFlags & brawlerRingout::kFlagDead) != 0u;
            if (isDead && !wasDead)
            {
                ++events.deaths;
                note.add(character, "death");
            }
            if (!isDead && wasDead)
            {
                ++events.respawns;
                note.add(character, "respawn");
            }

            const bool wasAttacking = was.machine.m_currentState == DAttackState::Attacking;
            const bool isAttacking = now.machine.m_currentState == DAttackState::Attacking;
            if (isAttacking && !wasAttacking && isRealAttackSequence(now.machine.m_activeAttackSequence)
                && now.machine.m_activeAttackSequence < events.swingStarts.size())
            {
                ++events.swingStarts[now.machine.m_activeAttackSequence];
                note.add(character, "swingStart(" + std::to_string(now.machine.m_activeAttackSequence) + ")");
            }
            if (isAttacking && wasAttacking && isRealAttackSequence(was.machine.m_activeAttackSequence)
                && now.machine.m_activeAttackSequence != was.machine.m_activeAttackSequence)
            {
                if (now.machine.m_activeAttackSequence == dAttackMachineSimulation::kRightFollowUpSequenceId
                    || now.machine.m_activeAttackSequence == dAttackMachineSimulation::kLeftFollowUpSequenceId)
                {
                    ++events.followUpChains;
                    note.add(character, "followUpChain(" + std::to_string(now.machine.m_activeAttackSequence) + ")");
                }
                else if (now.machine.m_activeAttackSequence == dAttackDirection::kForwardSequenceId && view.attackLeft && view.attackRight)
                {
                    ++events.dualPressRestarts;
                    note.add(character, "dualPressRestart");
                }
                else
                {
                    note.add(character, "chain(" + std::to_string(now.machine.m_activeAttackSequence) + ")");
                }
            }
            if (now.machine.m_queuedAttackSequence == dAttackDirection::kForwardSequenceId
                && was.machine.m_queuedAttackSequence != dAttackDirection::kForwardSequenceId)
            {
                ++events.dualPressQueues;
                note.add(character, "dualPressQueued");
            }
            if (wasAttacking && isRealAttackSequence(was.machine.m_activeAttackSequence) && now.machine.m_currentState == DAttackState::Idle)
            {
                lastSwingEnd[id] = tick;
                note.add(character, "swingEnd");
            }

            const bool launched = isAttacking && now.machine.m_activeAttackSequence == kHadoukenSequenceSentinel
                && now.machine.m_timeInCurrentState == 0.f;
            if (launched)
            {
                const bool repeat = wasAttacking && was.machine.m_activeAttackSequence == kHadoukenSequenceSentinel;
                ++(repeat ? events.hadoukenRepeats : events.hadoukenLaunches);
                const bool held = dAttackMachineSimulation::wantsHeldProjectile(view);
                const bool motion = !held && view.triggeredActionId == inputSequence::kHadoukenActionId && view.attackLeft;
                events.heldShortcutHadoukens += held ? 1u : 0u;
                events.motionInputHadoukens += motion ? 1u : 0u;
                std::string what = repeat ? "hadoukenRepeat" : "hadoukenLaunch";
                what += held ? "(held)" : motion ? "(motion)" : "(action)";
                if (!repeat && lastSwingEnd.contains(id) && tick - lastSwingEnd[id] <= kRightAfterTicks)
                {
                    ++events.hadoukensRightAfterASwing;
                    what += "(rightAfterSwing+" + std::to_string(tick - lastSwingEnd[id]) + ")";
                }
                note.add(character, what);
            }

            if (wasAttacking && isRealAttackSequence(was.machine.m_activeAttackSequence) && was.radial.attackTimer > 0.3f
                && was.machine.m_queuedAttackSequence == InvalidAttackSequenceId && button && !(view.attackLeft && view.attackRight)
                && dAttackMachineSimulation::wantsHeldProjectile(view) && !inbound.wasHitThisTick && !inbound.wasGuardBlockedThisTick
                && now.machine.m_queuedAttackSequence == InvalidAttackSequenceId)
            {
                const unsigned int pressed = dAttackDirection::classify(view.aimDirection, glm::vec3(view.moveDirectionWorld),
                    glm::vec2(view.moveDirection));
                if (dAttackMachineSimulation::followUpSequenceFor(was.radialIc.activeAttackSequence, pressed) != InvalidAttackSequenceId)
                {
                    ++events.heldProjectilePressesDeferringAFollowUp;
                    note.add(character, "heldProjectilePressDefersFollowUp");
                }
            }

            const uint32_t newMeleeHits = now.radialLog.meleeHits - was.radialLog.meleeHits;
            if (newMeleeHits > 0u)
            {
                events.meleeHits += newMeleeHits;
                meleeHitsOn[now.radialLog.lastMeleeTarget] += newMeleeHits;
                note.add(character, "meleeHit->" + std::to_string(now.radialLog.lastMeleeTarget));
            }
            if (now.radialLog.guardBlocks != was.radialLog.guardBlocks)
            {
                events.meleeGuardBlocks += now.radialLog.guardBlocks - was.radialLog.guardBlocks;
                note.add(character, "meleeGuardBlocked");
            }
            const uint32_t newProjectileHits = now.projectileLog.projectileHits - was.projectileLog.projectileHits;
            if (newProjectileHits > 0u)
            {
                events.projectileHits += newProjectileHits;
                const uint32_t target = now.projectileLog.lastProjectileTarget;
                projectileHitsOn[target] += newProjectileHits;
                std::string what = "projectileHit->" + std::to_string(target);
                if (before.contains(target) && before.at(target).machine.m_currentState == DAttackState::HitFlinch)
                {
                    ++events.projectileHitsOnAFlinchingTarget;
                    what += "(onFlinch)";
                    const auto& targetInbound = scene.storage.template get<SimulatableBrawler>(target)
                                                    .getAllState()
                                                    .getDerivedState()
                                                    .template get<brawlerHitRouting::derivedState::InboundHit>();
                    const HitReactionSpec& row = scene.staticData.m_projectileHitOnFlinchReaction;
                    if (targetInbound.wasHitThisTick && targetInbound.reactionKind == row.kind
                        && row.kind != scene.staticData.m_projectileHitReaction.kind)
                    {
                        ++events.projectileHitsTakingTheOnFlinchRow;
                        what += "(onFlinchRow)";
                    }
                }
                note.add(character, what);
            }
            if (now.projectileLog.projectileBlocks != was.projectileLog.projectileBlocks)
            {
                events.projectileBlocks += now.projectileLog.projectileBlocks - was.projectileLog.projectileBlocks;
                note.add(character, "projectileBlocked");
            }

            for (std::size_t slot = 0; slot < now.projectiles.slots.size(); ++slot)
            {
                const brawlerProjectileSimulation::ProjectileSlot& n = now.projectiles.slots[slot];
                const brawlerProjectileSimulation::ProjectileSlot& w = was.projectiles.slots[slot];
                if (n.spawnTick == tick && w.spawnTick != tick)
                {
                    ++events.projectileSpawns;
                    note.add(character, "projectileSpawn(slot" + std::to_string(slot) + ")");
                }
                if (n.endReason != w.endReason && n.endReason == static_cast<uint8_t>(brawlerProjectileSimulation::SlotOutcome::CancelledByProjectile))
                {
                    ++events.projectileCancels;
                    ++cancelsThisTick;
                    cancelledBy[id] = true;
                    note.add(character, "projectileCancelled(slot" + std::to_string(slot) + ")");
                }
                if (n.endReason != w.endReason && n.endReason == 1u)
                    note.add(character, "projectileExpired(slot" + std::to_string(slot) + ")");
                alive += n.isAlive(tick) ? 1u : 0u;
            }
            if (inbound.wasHitThisTick)
                note.add(character, "inboundHit(kind" + std::to_string(static_cast<unsigned>(inbound.reactionKind)) + ")");
            if (inbound.wasGuardBlockedThisTick)
                note.add(character, "inboundGuardBlocked");
        }
        for (const auto& [target, count] : meleeHitsOn)
        {
            if (projectileHitsOn.contains(target))
            {
                ++events.sameTickSwingAndProjectileHits;
                note.text += " sameTickSwingAndProjectileHit->" + std::to_string(target);
            }
        }
        if (cancelsThisTick >= 2u && cancelledBy.size() >= 2u)
            ++events.cancelledPairs;
        events.mostProjectilesAlive = std::max(events.mostProjectilesAlive, alive);
        onTick(tick, scene, note.text);
    }
    return events;
}

} // namespace goldenTraceReferenceScene
