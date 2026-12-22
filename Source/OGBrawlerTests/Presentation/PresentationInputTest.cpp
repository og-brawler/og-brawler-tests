// SPDX-License-Identifier: BUSL-1.1
// docs/PresentationInputTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/Presentation/BrawlerPresentation.h"
#include "OGBrawler/Presentation/BrawlerPresentationInput.h"

#include "../BrawlerSimulationMocks.h"
#if __has_include("OGSimulationJolt/JoltWorld.h")
#include "../Attacks/Interaction/InteractionGoldenTraceSlopeScenario.h"
#include "../Attacks/Radial/GoldenTraceRadialScenario.h"
#include "../GoldenTrace/GoldenTraceScene.h"
#include "../GoldenTrace/GoldenTraceSlopeScenario.h"
#define OG_PRESENTATION_INPUT_TEST_HAS_JOLT 1
#else
#define OG_PRESENTATION_INPUT_TEST_HAS_JOLT 0
#endif

#include "OGBrawler/Attack/AttackId.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/Attack/HitReaction.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/SimCharacterId.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGSimulation/BodyId.h"
#include "OGSimulation/CorrectionStateBufferCodec.h"
#include "OGSimulation/Network/SimPayloadBuffers.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SimulationInputResolution.h"
#include "OGSimulation/SimulationTimeContext.h"

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

namespace presentationInputTests
{
namespace
{

using brawlerPresentation::PresentationClock;
using brawlerPresentation::PresentationInput;
using brawlerPresentation::PresentedMachineState;

struct NoLocalInput
{
    bool hasInputComponent() const { return false; }
    glm::vec3 buildAimDirection() const { return simFrame::kForward; }
};

bool sameBits(float a, float b)
{
    return std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b);
}

std::string differenceOf(const PresentationInput& a, const PresentationInput& b)
{
    std::string fields;
    const auto note = [&](bool same, const char* name)
    {
        if (!same)
            fields += std::string(fields.empty() ? "" : ",") + name;
    };
    note(a.simId == b.simId, "simId");
    note(a.clock.displayTick == b.clock.displayTick && sameBits(a.clock.stepSeconds, b.clock.stepSeconds), "clock");
    note(a.flags == b.flags, "flags");
    note(sameBits(a.root.x, b.root.x) && sameBits(a.root.y, b.root.y) && sameBits(a.root.z, b.root.z), "root");
    note(sameBits(a.facing.w, b.facing.w) && sameBits(a.facing.x, b.facing.x) && sameBits(a.facing.y, b.facing.y)
            && sameBits(a.facing.z, b.facing.z),
        "facing");
    note(sameBits(a.guardUp.x, b.guardUp.x) && sameBits(a.guardUp.y, b.guardUp.y) && sameBits(a.guardUp.z, b.guardUp.z),
        "guardUp");
    note(sameBits(a.simFacingWorld.x, b.simFacingWorld.x) && sameBits(a.simFacingWorld.y, b.simFacingWorld.y), "simFacingWorld");
    note(sameBits(a.planarVelocityWorld.x, b.planarVelocityWorld.x) && sameBits(a.planarVelocityWorld.y, b.planarVelocityWorld.y),
        "planarVelocityWorld");
    note(a.machineState == b.machineState, "machineState");
    note(a.hitReaction == b.hitReaction, "hitReaction");
    note(a.hitTargetCount == b.hitTargetCount, "hitTargetCount");
    note(a.swingSequence == b.swingSequence, "swingSequence");
    note(a.ticksInState == b.ticksInState, "ticksInState");
    note(a.swingTicks == b.swingTicks, "swingTicks");
    note(a.respawnAtTick == b.respawnAtTick, "respawnAtTick");
    note(a.intent.has_value() == b.intent.has_value()
            && (!a.intent || (sameBits(a.intent->aimWorld.x, b.intent->aimWorld.x) && sameBits(a.intent->aimWorld.y, b.intent->aimWorld.y)
                && sameBits(a.intent->moveWorld.x, b.intent->moveWorld.x) && sameBits(a.intent->moveWorld.y, b.intent->moveWorld.y))),
        "intent");
    note(a.newestInputActions.has_value() == b.newestInputActions.has_value()
            && (!a.newestInputActions
                || (a.newestInputActions->attackLeft == b.newestInputActions->attackLeft
                    && a.newestInputActions->attackRight == b.newestInputActions->attackRight
                    && a.newestInputActions->triggeredActionId == b.newestInputActions->triggeredActionId
                    && a.newestInputActions->appliesAtTick == b.newestInputActions->appliesAtTick)),
        "newestInputActions");
    note(sameBits(a.simFacing.w, b.simFacing.w) && sameBits(a.simFacing.x, b.simFacing.x) && sameBits(a.simFacing.y, b.simFacing.y)
            && sameBits(a.simFacing.z, b.simFacing.z),
        "simFacing");
    note(a.walk.has_value() == b.walk.has_value()
            && (!a.walk || (a.walk->ticks == b.walk->ticks && a.walk->startMoveWorld == b.walk->startMoveWorld
                && a.walk->startAimWorld == b.walk->startAimWorld)),
        "walk");
    note(a.predictedAttack == b.predictedAttack, "predictedAttack");
    note(sameBits(a.swingFrame.w, b.swingFrame.w) && sameBits(a.swingFrame.x, b.swingFrame.x) && sameBits(a.swingFrame.y, b.swingFrame.y)
            && sameBits(a.swingFrame.z, b.swingFrame.z),
        "swingFrame");
    note(sameBits(a.groundNormal.x, b.groundNormal.x) && sameBits(a.groundNormal.y, b.groundNormal.y)
            && sameBits(a.groundNormal.z, b.groundNormal.z),
        "groundNormal");
    note(sameBits(a.groundPoint.x, b.groundPoint.x) && sameBits(a.groundPoint.y, b.groundPoint.y)
            && sameBits(a.groundPoint.z, b.groundPoint.z),
        "groundPoint");
    note(a.moveEdge == b.moveEdge, "moveEdge");
    return fields;
}

PresentationInput recordOf(const simulatableBrawler::State& state, std::uint32_t tick, float stepSeconds, unsigned int id)
{
    return brawlerPresentation::presentationInputOf(state, PresentationClock{tick, stepSeconds}, static_cast<SimCharacterId>(id),
        glm::vec3(0.f), static_cast<const NoLocalInput*>(nullptr));
}

namespace replay
{

inline constexpr float kDt = 1.f / 60.f;
inline constexpr unsigned int kCharacter = 1u;
inline constexpr std::uint32_t kSwingPressTick = 3u;
inline constexpr std::uint32_t kCorrectionTick = 12u;
inline constexpr std::uint32_t kThrowTick = 50u;
inline constexpr std::uint32_t kSecondSwingPressTick = 100u;
inline constexpr std::uint32_t kLastReplayedTick = 140u;

struct Peer
{
    simulatableBrawler::StaticData staticData;
    SimulatableBrawler character;
    brawlerTestMocks::MockPhysicsAdapter phys{ 8u };
    brawlerTestMocks::MockSpatialQueryAdapter query;

    Peer()
        : character(staticData)
    {
        const BodyId capsule{ 5u };
        std::uint32_t nextBody = 0u;
        character.editPhysicsComposite().forEach([&](auto& decl)
        {
            using D = std::decay_t<decltype(decl)>;
            decl.bindings.ownBodyId = BodyId{ nextBody++ };
            decl.bindings.parentBodyId = capsule;
            decl.bindings.attachmentOffset = D::attachmentOffset(D::staticDataOf(staticData));
        });
        character.setCharacterBindings({ capsule });
    }

    void tick(std::uint32_t t, const simulatableBrawler::PlayerInput& input)
    {
        character.integrate(SimulationTimeStep(t, false, StepKind::Normal, kDt), input, phys, query, staticData);
    }

    const simulatableBrawler::State& state() const { return character.getAllState().getState(); }
    simulatableBrawler::State& editState() { return character.editAllState().editState(); }
    PresentationInput record(std::uint32_t t) const { return recordOf(state(), t, kDt, kCharacter); }
};

simulatableBrawler::PlayerInput inputAt(std::uint32_t tick)
{
    simulatableBrawler::PlayerInput input = simulatableBrawler::getZeroPlayerInput();
    input.aimDirection = simFrame::kForward;
    if (tick >= kSwingPressTick && tick < kSwingPressTick + 2u)
    {
        input.attackRight = true;
        input.moveStick = glm::vec2(0.f, 1.f);
        input.moveDirectionWorld = simFrame::kRight;
    }
    if (tick == kThrowTick)
        input.triggeredActionId = inputSequence::kHadoukenActionId;
    if (tick >= kSecondSwingPressTick && tick < kSecondSwingPressTick + 2u)
        input.attackLeft = true;
    return input;
}

struct ByteSink
{
    std::vector<std::uint8_t> bytes;

    template <typename T>
    void writeToBuffer(std::uint32_t offset, const T& value)
    {
        if (bytes.size() < offset + sizeof(T))
            bytes.resize(offset + sizeof(T), 0xCDu);
        std::memcpy(bytes.data() + offset, &value, sizeof(T));
    }

    template <typename T>
    T readFromBuffer(std::uint32_t offset) const
    {
        T value;
        std::memcpy(&value, bytes.data() + offset, sizeof(T));
        return value;
    }
};

simulatableBrawler::State adoptOverTheWire(const simulatableBrawler::State& authority, std::uint32_t tick)
{
    ByteSink buffer;
    buffer.bytes.assign(CorrectionStateBuffer::kBufferBytes, 0xCDu);
    correctionStateBuffer::write(buffer, authority, tick, kNoInputCaptureTick);
    simulatableBrawler::State adopted;
    std::uint32_t appliedCaptureTick = 0u;
    const std::uint32_t readTick = correctionStateBuffer::readInto(buffer, adopted, appliedCaptureTick);
    REQUIRE(readTick == tick);
    return adopted;
}

void mispredictTheAttack(simulatableBrawler::State& state)
{
    auto& machine = state.edit<dAttackMachineSimulation::State>();
    machine.m_currentState = DAttackState::HitFlinch;
    machine.m_timeInCurrentState = 0.125f;
    machine.m_activeAttackSequence = InvalidAttackSequenceId;
    machine.m_hitReaction = HitReactionKind::Knockback;
    machine.m_flinchDuration = 0.75f;
    auto& radial = state.edit<dAttackRadialSimulation::State>();
    radial.attackTimer = 0.5f;
    radial.currenSequenceId = 2u;
    radial.hitTargets[0] = static_cast<SimCharacterId>(7u);
}

} // namespace replay

#if OG_PRESENTATION_INPUT_TEST_HAS_JOLT

using RadialScene = goldenTraceScene::Scene<goldenTraceRadialScenario::Scenario>;
constexpr float kSceneDt = goldenTraceRadialScenario::Scenario::kDtSeconds;
constexpr unsigned int kA = goldenTraceRadialScenario::kCharacterA;
constexpr unsigned int kB = goldenTraceRadialScenario::kCharacterB;

PresentationInput sceneRecordOf(const RadialScene& scene, unsigned int id, std::uint32_t tick)
{
    return recordOf(scene.storage.template get<SimulatableBrawler>(id).getAllState().getState(), tick, kSceneDt, id);
}

using ReactionScenario = goldenTraceSlopeScenario::Scenario;
using ReactionScene = goldenTraceScene::Scene<ReactionScenario>;

bool sameBits(const glm::vec2& a, const glm::vec2& b)
{
    return sameBits(a.x, b.x) && sameBits(a.y, b.y);
}

#endif

} // namespace
} // namespace presentationInputTests

using namespace presentationInputTests;

#if OG_PRESENTATION_INPUT_TEST_HAS_JOLT

TEST_CASE("PresentationInput.ASwingCountsItsTicksFromItsStart", "[CharacterViz][PresentationInput]")
{
    constexpr std::uint32_t kStart = goldenTraceRadialScenario::kHittingForwardSwingTick;
    RadialScene scene(std::nullopt, 1.f);
    std::uint32_t checked = 0u;
    for (std::uint32_t tick = 1u; tick <= kStart + 34u; ++tick)
    {
        scene.step(tick);
        if (tick < kStart - 2u)
            continue;
        const PresentationInput record = sceneRecordOf(scene, kA, tick);
        INFO("tick " << tick);
        CHECK(record.simId == static_cast<SimCharacterId>(kA));
        CHECK(record.clock.displayTick == tick);
        CHECK(sameBits(record.clock.stepSeconds, kSceneDt));
        CHECK(record.flags == brawlerPresentation::kPresentationFlagSupported);
        if (tick < kStart || tick > kStart + 32u)
        {
            CHECK(record.machineState == PresentedMachineState::Idle);
            CHECK(record.swingSequence == brawlerPresentation::kNoSwingSequence);
            CHECK(record.swingTicks == 0);
            CHECK_FALSE(brawlerPresentation::isSwing(record));
        }
        else
        {
            CHECK(record.machineState == PresentedMachineState::Attacking);
            CHECK(record.swingSequence == 4u);
            CHECK(record.ticksInState == static_cast<std::int32_t>(tick - kStart));
            CHECK(record.swingTicks == (tick < kStart + 32u ? static_cast<std::int32_t>(tick - kStart + 1u) : 0));
            CHECK(brawlerPresentation::isSwing(record));
        }
        ++checked;
    }
    CHECK(sceneRecordOf(scene, kA, kStart + 34u).ticksInState == 1);
    CHECK(checked == 37u);
}

TEST_CASE("PresentationInput.ADualTapRestartsTheSwingTimerButNotTheStateTime", "[CharacterViz][PresentationInput]")
{
    constexpr std::uint32_t kOpening = goldenTraceRadialScenario::kDualOpeningTick;
    RadialScene scene(std::nullopt, 1.f);
    std::uint32_t restarts = 0u;
    std::optional<PresentationInput> previous;
    for (std::uint32_t tick = 1u; tick <= kOpening + 34u; ++tick)
    {
        scene.step(tick);
        const PresentationInput record = sceneRecordOf(scene, kA, tick);
        if (previous && brawlerPresentation::isSwing(*previous) && brawlerPresentation::isSwing(record)
            && record.swingTicks > 0 && record.swingTicks <= previous->swingTicks && record.ticksInState == previous->ticksInState + 1)
            ++restarts;
        previous = record;
        if (tick < kOpening)
            continue;
        INFO("tick " << tick);
        if (tick == kOpening)
        {
            CHECK(record.swingSequence == 0u);
            CHECK(record.ticksInState == 0);
            CHECK(record.swingTicks == 1);
        }
        else if (tick <= kOpening + 32u)
        {
            CHECK(record.machineState == PresentedMachineState::Attacking);
            CHECK(record.swingSequence == 4u);
            CHECK(record.ticksInState == static_cast<std::int32_t>(tick - kOpening));
            CHECK(record.swingTicks == static_cast<std::int32_t>(tick == kOpening + 1u ? 1u : tick - kOpening));
        }
        else if (tick == kOpening + 33u)
        {
            CHECK(record.machineState == PresentedMachineState::Attacking);
            CHECK(record.swingTicks == 0);
        }
        else
        {
            CHECK(record.machineState == PresentedMachineState::Idle);
            CHECK(record.ticksInState == 0);
        }
    }
    CHECK(restarts == 1u);
}

TEST_CASE("PresentationInput.AChainFollowUpRestartsTheSwingTimer", "[CharacterViz][PresentationInput]")
{
    constexpr std::uint32_t kOpening = goldenTraceRadialScenario::kChainOpeningTick;
    constexpr std::uint32_t kFollowUpStart = 303u;
    RadialScene scene(std::nullopt, 1.f);
    for (std::uint32_t tick = 1u; tick <= kFollowUpStart + 2u; ++tick)
    {
        scene.step(tick);
        if (tick < kFollowUpStart - 2u)
            continue;
        const PresentationInput record = sceneRecordOf(scene, kA, tick);
        INFO("tick " << tick);
        CHECK(record.machineState == PresentedMachineState::Attacking);
        CHECK(record.ticksInState == static_cast<std::int32_t>(tick - kOpening));
        CHECK(record.swingSequence == (tick < kFollowUpStart ? 0u : 2u));
        CHECK(record.swingTicks
            == (tick < kFollowUpStart - 1u ? 42 : tick == kFollowUpStart - 1u ? 0 : static_cast<std::int32_t>(tick - kFollowUpStart + 1u)));
    }
}

TEST_CASE("PresentationInput.AHitShowsOnTheHitterAndOnTheCharacterHit", "[CharacterViz][PresentationInput]")
{
    constexpr std::uint32_t kSwing = goldenTraceRadialScenario::kHittingForwardSwingTick;
    constexpr std::uint32_t kLanded = 158u;
    constexpr std::uint32_t kRecovered = 202u;
    RadialScene scene(std::nullopt, 1.f);
    for (std::uint32_t tick = 1u; tick <= kRecovered + 1u; ++tick)
    {
        scene.step(tick);
        if (tick < kSwing)
            continue;
        const PresentationInput hitter = sceneRecordOf(scene, kA, tick);
        const PresentationInput hit = sceneRecordOf(scene, kB, tick);
        INFO("tick " << tick);
        CHECK(hitter.hitTargetCount == (tick >= kLanded && tick < kSwing + 32u ? 1u : 0u));
        CHECK(hit.hitTargetCount == 0u);
        if (tick < kLanded || tick >= kRecovered)
        {
            CHECK(hit.machineState == PresentedMachineState::Idle);
            CHECK(hit.flags == brawlerPresentation::kPresentationFlagSupported);
        }
        else
        {
            CHECK(hit.machineState == PresentedMachineState::HitFlinch);
            CHECK(hit.hitReaction == brawlerPresentation::PresentedHitReaction::Stun);
            CHECK(hit.ticksInState == static_cast<std::int32_t>(tick - kLanded));
            CHECK(hit.flags == (brawlerPresentation::kPresentationFlagSupported | brawlerPresentation::kPresentationFlagFrozen));
            CHECK(hit.swingSequence == brawlerPresentation::kNoSwingSequence);
        }
    }
}

TEST_CASE("PresentationInput.ThePoseFrameKeepsItsFieldsOnEveryTick", "[CharacterViz][PresentationInput]")
{
    RadialScene scene(std::nullopt, 1.f);
    std::uint32_t checked = 0u;
    std::uint32_t mismatches = 0u;
    std::uint32_t swingTicks = 0u;
    std::uint32_t turnedTicks = 0u;
    for (std::uint32_t tick = 1u; tick <= goldenTraceRadialScenario::kSceneTicks; ++tick)
    {
        scene.step(tick);
        for (const unsigned int id : {kA, kB})
        {
            const simulatableBrawler::State& state = scene.storage.template get<SimulatableBrawler>(id).getAllState().getState();
            const auto& movement = state.get<brawlerMovementSimulation::State>();
            const auto& machine = state.get<dAttackMachineSimulation::State>();
            const auto& guard = state.get<dAttackGuardSimulation::State>();
            const glm::vec3 root = movement.bodyState.position;
            const PresentationInput record = brawlerPresentation::presentationInputOf(state, PresentationClock{tick, kSceneDt},
                static_cast<SimCharacterId>(id), root, static_cast<const NoLocalInput*>(nullptr), brawlerPresentation::FacingRule::GuardBody);
            const brawlerPresentation::BrawlerPoseFrame frame = brawlerPresentation::poseFrameOf(record);
            const glm::quat facing = brawlerPresentation::facingRotationOf(brawlerPresentation::horizontalFacingOf(
                brawlerPresentation::remoteFacingOf(brawlerPresentation::FacingRule::GuardBody, guard)));
            const std::uint32_t supported
                = (movement.flags & brawlerMovementSimulation::kFlagSupportMask) != 0u ? brawlerPresentation::kPoseFlagSupported : 0u;
            const std::uint32_t frozen
                = (movement.flags & brawlerMovementSimulation::kFlagFrozen) != 0u ? brawlerPresentation::kPoseFlagFrozen : 0u;
            const glm::vec3 guardUp = dAttackVisualizationUtils::guardBodyUp(guard);
            const bool same = frame.simId == static_cast<SimCharacterId>(id) && frame.tintIndex == vizPalette::tintIndexFor(frame.simId)
                && frame.flags == (supported | frozen) && frame.machineState == machine.m_currentState
                && frame.activeAttackSequence == machine.m_activeAttackSequence && sameBits(frame.guardUp.x, guardUp.x)
                && sameBits(frame.guardUp.y, guardUp.y) && sameBits(frame.guardUp.z, guardUp.z) && sameBits(frame.rootPosition.x, root.x)
                && sameBits(frame.rootPosition.y, root.y) && sameBits(frame.rootPosition.z, root.z) && sameBits(frame.facing.w, facing.w)
                && sameBits(frame.facing.x, facing.x) && sameBits(frame.facing.y, facing.y) && sameBits(frame.facing.z, facing.z);
            mismatches += same ? 0u : 1u;
            swingTicks += isRealAttackSequence(machine.m_activeAttackSequence) ? 1u : 0u;
            turnedTicks += std::abs(facing.w) < 0.999f ? 1u : 0u;
            ++checked;
        }
    }
    CHECK(checked == 2u * goldenTraceRadialScenario::kSceneTicks);
    CHECK(swingTicks > 0u);
    CHECK(turnedTicks > 0u);
    CHECK(mismatches == 0u);
}

TEST_CASE("PresentationInput.TheSimFacingIsTheGuardBodysFacingOnEveryTick", "[CharacterViz][PresentationInput]")
{
    const glm::vec2 plainForward = brawlerPresentation::authoredPlanarOf(simFrame::kForward);
    RadialScene scene(std::nullopt, 1.f);
    std::uint32_t checked = 0u;
    std::uint32_t mismatches = 0u;
    std::uint32_t notForward = 0u;
    std::uint32_t offTheAxis = 0u;
    for (std::uint32_t tick = 1u; tick <= goldenTraceRadialScenario::kSceneTicks; ++tick)
    {
        scene.step(tick);
        for (const unsigned int id : {kA, kB})
        {
            const simulatableBrawler::State& state = scene.storage.template get<SimulatableBrawler>(id).getAllState().getState();
            const glm::vec2 guardFacing = brawlerPresentation::authoredPlanarOf(
                brawlerPresentation::remoteFacingOf(brawlerPresentation::FacingRule::GuardBody, state.get<dAttackGuardSimulation::State>()));
            const PresentationInput record = sceneRecordOf(scene, id, tick);
            mismatches += sameBits(record.simFacingWorld, guardFacing) ? 0u : 1u;
            const glm::vec2 turnedForward = brawlerPresentation::authoredPlanarOf(record.simFacing * simFrame::kForward);
            mismatches += glm::length(turnedForward - guardFacing) < 1e-5f ? 0u : 1u;
            notForward += glm::length(record.simFacingWorld - plainForward) > 0.5f ? 1u : 0u;
            offTheAxis += std::abs(record.simFacingWorld.y) > 0.1f ? 1u : 0u;
            ++checked;
            if (tick == 1u)
            {
                INFO("tick 1, character " << id);
                CHECK(glm::length(record.simFacingWorld - glm::vec2(id == kA ? -1.f : 1.f, 0.f)) < 1e-5f);
            }
        }
    }
    CHECK(checked == 2u * goldenTraceRadialScenario::kSceneTicks);
    CHECK(mismatches == 0u);
    CHECK(notForward > 0u);
    CHECK(offTheAxis > 0u);
}

TEST_CASE("PresentationInput.AKnockbackAndAStunShowTheSimulationsReaction", "[CharacterViz][PresentationInput]")
{
    ReactionScene scene(std::nullopt, 1.f);
    struct Seen
    {
        unsigned int id = 0u;
        std::optional<HitReactionKind> reaction;
    };
    std::vector<Seen> seen;
    for (const goldenTraceScene::Character& character : ReactionScenario::characters())
        seen.push_back(Seen{character.id, std::nullopt});
    std::uint32_t knockbacks = 0u;
    std::uint32_t stuns = 0u;
    std::uint32_t flinchTicks = 0u;
    std::uint32_t heldMismatches = 0u;
    for (std::uint32_t tick = 1u; tick <= ReactionScenario::kScenarioTicks; ++tick)
    {
        scene.step(tick);
        for (Seen& character : seen)
        {
            const SimulatableBrawler& brawler = scene.storage.template get<SimulatableBrawler>(character.id);
            const auto& inbound = brawler.getAllState().getDerivedState().get<brawlerHitRouting::derivedState::InboundHit>();
            const PresentationInput record = recordOf(brawler.getAllState().getState(), tick, ReactionScenario::kDtSeconds, character.id);
            if (inbound.wasHitThisTick)
            {
                INFO("tick " << tick << ", character " << character.id);
                CHECK(record.machineState == PresentedMachineState::HitFlinch);
                CHECK(record.ticksInState == 0);
                CHECK(static_cast<std::uint8_t>(record.hitReaction) == static_cast<std::uint8_t>(inbound.reactionKind));
                character.reaction = inbound.reactionKind;
                knockbacks += inbound.reactionKind == HitReactionKind::Knockback ? 1u : 0u;
                stuns += inbound.reactionKind == HitReactionKind::Stun ? 1u : 0u;
            }
            if (record.machineState == PresentedMachineState::HitFlinch && character.reaction)
            {
                ++flinchTicks;
                heldMismatches += static_cast<std::uint8_t>(record.hitReaction) == static_cast<std::uint8_t>(*character.reaction) ? 0u : 1u;
            }
        }
    }
    CHECK(knockbacks > 0u);
    CHECK(stuns > 0u);
    CHECK(flinchTicks > knockbacks + stuns);
    CHECK(heldMismatches == 0u);
}

#endif

TEST_CASE("PresentationInput.ARollbackResimulationRebuildsTheFirstPassRecord", "[CharacterViz][PresentationInput]")
{
    using namespace presentationInputTests::replay;
    constexpr std::uint32_t kCorrectionArrives = kCorrectionTick + 8u;

    Peer authority;
    std::vector<PresentationInput> firstPass(kLastReplayedTick + 1u);
    std::optional<simulatableBrawler::State> slotAtCorrection;
    for (std::uint32_t t = 1u; t <= kLastReplayedTick; ++t)
    {
        authority.tick(t, inputAt(t));
        firstPass[t] = authority.record(t);
        if (t == kCorrectionTick)
            slotAtCorrection = authority.state();
    }

    Peer client;
    for (std::uint32_t t = 1u; t <= kCorrectionTick; ++t)
    {
        client.tick(t, inputAt(t));
        INFO("shared tick " << t);
        CHECK(differenceOf(client.record(t), firstPass[t]).empty());
    }
    mispredictTheAttack(client.editState());
    std::uint32_t mispredictedTicks = 0u;
    for (std::uint32_t t = kCorrectionTick + 1u; t <= kCorrectionArrives; ++t)
    {
        client.tick(t, inputAt(t));
        mispredictedTicks += differenceOf(client.record(t), firstPass[t]).empty() ? 0u : 1u;
    }
    CHECK(mispredictedTicks == kCorrectionArrives - kCorrectionTick);

    client.editState() = adoptOverTheWire(*slotAtCorrection, kCorrectionTick);
    client.character.firstResimStep(client.phys, 0);
    std::uint32_t swingTicks = 0u;
    std::uint32_t throwTicks = 0u;
    for (std::uint32_t t = kCorrectionTick + 1u; t <= kLastReplayedTick; ++t)
    {
        client.tick(t, inputAt(t));
        const PresentationInput resimulated = client.record(t);
        INFO("tick " << t << (t <= kCorrectionArrives ? " (resimulated)" : " (after the correction)"));
        CHECK(differenceOf(resimulated, firstPass[t]) == "");
        swingTicks += brawlerPresentation::isSwing(resimulated) ? 1u : 0u;
        throwTicks += resimulated.swingSequence == brawlerPresentation::kThrowSequence ? 1u : 0u;
    }
    CHECK(swingTicks > 0u);
    CHECK(throwTicks > 0u);
}

namespace presentationInputTests
{
namespace
{

simulatableBrawler::State stateWithGuardTurned(float yawRadians)
{
    simulatableBrawler::AllState all;
    all.editState().edit<dAttackGuardSimulation::State>().bodyState.rotation = glm::angleAxis(yawRadians, simFrame::kTurnAxis);
    return all.getState();
}

} // namespace
} // namespace presentationInputTests

TEST_CASE("PresentationInput.ARemoteCharacterIsPresentedFromItsRelayedInput", "[CharacterViz][PresentationInput]")
{
    using namespace presentationInputTests;
    const simulatableBrawler::State state = stateWithGuardTurned(2.f);
    const PresentationClock clock{40u, 1.f / 60.f};
    const NoLocalInput noLiveInput;
    for (const float yaw : {0.f, 0.6f, 1.9f, 3.0f, -2.2f})
    {
        CAPTURE(yaw);
        simulatableBrawler::PlayerInput relayed = simulatableBrawler::getZeroPlayerInput();
        relayed.aimDirection = glm::angleAxis(yaw, simFrame::kTurnAxis) * simFrame::kForward;
        relayed.moveDirectionWorld = glm::angleAxis(yaw + 1.f, simFrame::kTurnAxis) * simFrame::kForward * 0.75f;
        for (const brawlerPresentation::FacingRule rule :
            {brawlerPresentation::FacingRule::LegacyForward, brawlerPresentation::FacingRule::GuardBody})
        {
            const PresentationInput record = brawlerPresentation::presentationInputOf(
                state, clock, static_cast<SimCharacterId>(2u), glm::vec3(0.f), &noLiveInput, rule, relayed);
            const glm::quat expected = brawlerPresentation::facingRotationOf(
                brawlerPresentation::horizontalFacingOf(relayed.aimDirection));
            CHECK((sameBits(record.facing.w, expected.w) && sameBits(record.facing.x, expected.x)
                && sameBits(record.facing.y, expected.y) && sameBits(record.facing.z, expected.z)));
            REQUIRE(record.intent.has_value());
            CHECK(record.intent->aimWorld == brawlerPresentation::authoredPlanarOf(relayed.aimDirection));
            CHECK(record.intent->moveWorld == brawlerPresentation::authoredPlanarOf(relayed.moveDirectionWorld));
            CHECK_FALSE(brawlerPresentation::hasFlag(record, brawlerPresentation::kPresentationFlagLocal));
        }
    }
}

TEST_CASE("PresentationInput.ARemoteCharacterWithNothingRelayedKeepsTheFacingRule", "[CharacterViz][PresentationInput]")
{
    using namespace presentationInputTests;
    const PresentationClock clock{40u, 1.f / 60.f};
    for (const float yaw : {0.f, 0.6f, 1.9f, 3.0f, -2.2f})
    {
        CAPTURE(yaw);
        const simulatableBrawler::State state = stateWithGuardTurned(yaw);
        const dAttackGuardSimulation::State& guard = state.get<dAttackGuardSimulation::State>();
        for (const brawlerPresentation::FacingRule rule :
            {brawlerPresentation::FacingRule::LegacyForward, brawlerPresentation::FacingRule::GuardBody})
        {
            const PresentationInput record = brawlerPresentation::presentationInputOf(
                state, clock, static_cast<SimCharacterId>(2u), glm::vec3(0.f), static_cast<const NoLocalInput*>(nullptr), rule,
                std::nullopt);
            const glm::quat expected = brawlerPresentation::facingRotationOf(
                brawlerPresentation::horizontalFacingOf(brawlerPresentation::remoteFacingOf(rule, guard)));
            CHECK((sameBits(record.facing.w, expected.w) && sameBits(record.facing.x, expected.x)
                && sameBits(record.facing.y, expected.y) && sameBits(record.facing.z, expected.z)));
            CHECK_FALSE(record.intent.has_value());
            CHECK_FALSE(record.newestInputActions.has_value());
            CHECK_FALSE(brawlerPresentation::hasFlag(record, brawlerPresentation::kPresentationFlagLocal));
        }
        const PresentationInput byDefault = recordOf(state, clock.displayTick, clock.stepSeconds, 2u);
        CHECK((sameBits(byDefault.facing.w, 1.f) && byDefault.facing.x == 0.f && byDefault.facing.y == 0.f
            && byDefault.facing.z == 0.f));
    }
}

TEST_CASE("PresentationInput.TheRuntimeOverloadReadsTheDisplayClockAndOnlyTheLiveIntent", "[CharacterViz][PresentationInput]")
{
    struct Clock
    {
        unsigned int predictionTick = 77u;
        float stepDeltaSeconds = 1.f / 60.f;
    };
    struct Tier
    {
        std::int32_t clientEffectiveInputDelayTicks = 2;
    };
    struct Snapshot
    {
        Clock clock;
        Tier tier;
    };
    struct NoCaptures
    {
        enum : std::size_t { kWindow = 1u };
        const simulatableBrawler::PlayerInput* at(std::uint32_t) const { return nullptr; }
    };
    struct Entry
    {
        RelayedInputArrivalRing relayedInputArrivals;
        RelayedReadObservationRing relayedReadObservations;
        NoCaptures localCaptures;
    };
    struct Runtime
    {
        simulatableBrawler::AllState state;
        bool hasSnapshot = true;
        Snapshot snapshot;
        std::optional<simulatableBrawler::PlayerInput> relayed;
        Entry entry;
        std::optional<simulatableBrawler::PlayerInput> getLastRelayedInput(unsigned int id) const
        {
            return id == 3u ? relayed : std::nullopt;
        }
        const Entry* findDisplayEntry(unsigned int id) const { return id == 3u ? &entry : nullptr; }
        const simulatableBrawler::AllState* findDisplayVizState(unsigned int id) const { return id == 3u ? &state : nullptr; }
        const Snapshot* getDisplaySnapshot() const { return hasSnapshot ? &snapshot : nullptr; }
    };
    struct AimOnlyInput
    {
        bool live = true;
        bool hasInputComponent() const { return live; }
        glm::vec3 buildAimDirection() const { return simFrame::kRight; }
    };
    struct LiveInput : AimOnlyInput
    {
        simulatableBrawler::PlayerInput buildLatestVisualizationInput() const
        {
            simulatableBrawler::PlayerInput input = simulatableBrawler::getZeroPlayerInput();
            input.moveDirectionWorld = simFrame::kForward * 0.5f;
            return input;
        }
        bool getLeftAttack() const { return true; }
        bool getRightAttack() const { return false; }
    };

    Runtime runtime;
    simulatableBrawler::State& state = runtime.state.editState();
    state.edit<brawlerMovementSimulation::State>().velocity = simFrame::kRight * 2.f;
    state.edit<brawlerMovementSimulation::State>().flags = static_cast<std::uint8_t>(1u << brawlerMovementSimulation::kFlagSupportShift);
    state.edit<brawlerRingout::State>().flags = brawlerRingout::kFlagDead;
    state.edit<brawlerRingout::State>().respawnAtTick = 120u;
    state.edit<dAttackMachineSimulation::State>().m_timeInCurrentState = 0.5f;
    runtime.state.editDerivedState().edit<brawlerMovementSimulation::DerivedState>().walkStart
        = brawlerMovementSimulation::WalkStart{70u, simFrame::kRight, simFrame::kForward};
    const SimCharacterId id = static_cast<SimCharacterId>(3u);

    LiveInput live;
    const std::optional<PresentationInput> local = brawlerPresentation::presentationInputOf(runtime, id, glm::vec3(1.f, 2.f, 3.f), &live);
    REQUIRE(local.has_value());
    CHECK(local->clock.displayTick == 77u);
    CHECK(sameBits(local->clock.stepSeconds, 1.f / 60.f));
    CHECK(local->ticksInState == 30);
    CHECK(local->root == glm::vec3(1.f, 2.f, 3.f));
    CHECK(local->flags
        == (brawlerPresentation::kPresentationFlagLocal | brawlerPresentation::kPresentationFlagSupported
            | brawlerPresentation::kPresentationFlagRingedOut));
    CHECK(local->respawnAtTick == 120u);
    CHECK(local->planarVelocityWorld == glm::vec2(-200.f, 0.f));
    REQUIRE(local->intent.has_value());
    CHECK(local->intent->aimWorld == glm::vec2(-1.f, 0.f));
    CHECK(local->intent->moveWorld == glm::vec2(0.f, 0.5f));
    CHECK(glm::length(local->facing * simFrame::kForward - simFrame::kRight) < 1e-6f);
    CHECK(brawlerPresentation::poseFrameOf(*local).flags
        == (brawlerPresentation::kPoseFlagLocal | brawlerPresentation::kPoseFlagSupported));

    const AimOnlyInput aimOnly;
    const std::optional<PresentationInput> noMove = brawlerPresentation::presentationInputOf(runtime, id, glm::vec3(0.f), &aimOnly);
    REQUIRE(noMove.has_value());
    CHECK_FALSE(noMove->intent.has_value());
    CHECK(brawlerPresentation::hasFlag(*noMove, brawlerPresentation::kPresentationFlagLocal));

    live.live = false;
    const std::optional<PresentationInput> remote = brawlerPresentation::presentationInputOf(runtime, id, glm::vec3(0.f), &live);
    REQUIRE(remote.has_value());
    CHECK_FALSE(remote->intent.has_value());
    CHECK_FALSE(brawlerPresentation::hasFlag(*remote, brawlerPresentation::kPresentationFlagLocal));

    REQUIRE(local->newestInputActions.has_value());
    CHECK(local->newestInputActions->attackLeft);
    CHECK_FALSE(local->newestInputActions->attackRight);
    CHECK(local->newestInputActions->appliesAtTick == std::optional<std::uint32_t>(80u));
    CHECK_FALSE(local->moveEdge.has_value());
    CHECK_FALSE(noMove->newestInputActions.has_value());
    CHECK_FALSE(remote->newestInputActions.has_value());

    runtime.relayed = simulatableBrawler::getZeroPlayerInput();
    runtime.relayed->aimDirection = -simFrame::kRight;
    runtime.relayed->moveDirectionWorld = simFrame::kRight * 0.25f;
    runtime.relayed->attackRight = true;
    runtime.entry.relayedInputArrivals.note(80u, 77u);
    RelayedReadObservation read;
    read.simTick = 77u;
    read.probeTick = 71u;
    read.probeTickFormed = true;
    runtime.entry.relayedReadObservations.note(read);
    const std::optional<PresentationInput> relayed = brawlerPresentation::presentationInputOf(runtime, id, glm::vec3(0.f), &live);
    REQUIRE(relayed.has_value());
    CHECK_FALSE(brawlerPresentation::hasFlag(*relayed, brawlerPresentation::kPresentationFlagLocal));
    CHECK(glm::length(relayed->facing * simFrame::kForward + simFrame::kRight) < 1e-6f);
    REQUIRE(relayed->intent.has_value());
    CHECK(relayed->intent->aimWorld == glm::vec2(1.f, 0.f));
    CHECK(relayed->intent->moveWorld == glm::vec2(-0.25f, 0.f));
    REQUIRE(relayed->newestInputActions.has_value());
    CHECK_FALSE(relayed->newestInputActions->attackLeft);
    CHECK(relayed->newestInputActions->attackRight);
    CHECK(relayed->newestInputActions->appliesAtTick == std::optional<std::uint32_t>(86u));

    REQUIRE(local->walk.has_value());
    CHECK(local->walk->ticks == 8u);
    CHECK(local->walk->startMoveWorld == glm::vec2(-1.f, 0.f));
    CHECK(local->walk->startAimWorld == glm::vec2(0.f, 1.f));
    CHECK(relayed->walk.has_value());
    CHECK(local->predictedAttack == brawlerPresentation::PredictedAttack{4u, 80u});
    CHECK_FALSE(relayed->predictedAttack.has_value());
    runtime.entry.relayedInputArrivals = RelayedInputArrivalRing{};
    runtime.entry.relayedInputArrivals.note(76u, 77u);
    CHECK(brawlerPresentation::presentationInputOf(runtime, id, glm::vec3(0.f), &live)->predictedAttack
        == brawlerPresentation::PredictedAttack{brawlerPresentation::kThrowSequence, 82u});

    live.live = true;
    const std::optional<PresentationInput> localBesideARelayedInput
        = brawlerPresentation::presentationInputOf(runtime, id, glm::vec3(1.f, 2.f, 3.f), &live);
    REQUIRE(localBesideARelayedInput.has_value());
    CHECK(differenceOf(*local, *localBesideARelayedInput) == "");
    live.live = false;

    CHECK_FALSE(brawlerPresentation::presentationInputOf(runtime, SimCharacterId::None, glm::vec3(0.f), &live).has_value());
    CHECK_FALSE(brawlerPresentation::presentationInputOf(runtime, static_cast<SimCharacterId>(4u), glm::vec3(0.f), &live).has_value());
    runtime.hasSnapshot = false;
    CHECK_FALSE(brawlerPresentation::presentationInputOf(runtime, id, glm::vec3(0.f), &live).has_value());
}

#endif // WITH_LOW_LEVEL_TESTS
