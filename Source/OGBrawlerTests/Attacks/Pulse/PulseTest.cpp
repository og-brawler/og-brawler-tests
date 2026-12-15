// SPDX-License-Identifier: BUSL-1.1
// docs/PulseTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "catch_amalgamated.hpp"
#include "OGBrawler/Attack/BrawlerInboundHit.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/Attack/HitEvent.h"
#include "OGBrawler/Attacks/Pulse/PulseHitDetectionSystem.h"
#include "OGBrawler/Attacks/Pulse/PulseSimulation.h"
#include "OGBrawler/BrawlerComposition.h"
#include "OGBrawler/BrawlerInputPackaging.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
#include "OGBrawler/Movement/MovementQueries.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGSimulation/BodyId.h"
#include "OGSimulation/PhysicsBodyAdapter.h"
#include "OGSimulation/PhysicsBodyState.h"
#include "OGSimulation/SimulationComposite.h"
#include "OGSimulation/SimulationDependencies.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SimulationObjectStorage.h"
#include "OGSimulation/SimulationSerialization.h"
#include "OGSimulation/SimulationTimeContext.h"
#include "OGSimulation/SpatialQueryAdapter.h"
#include "OGSimulation/SpatialQueryResult.h"
#include "OGSimulation/SystemDependencies.h"
#include "OGSimulation/SystemsExecutor.h"
#include "../../BrawlerTestInputs.h"

namespace pulseTests
{

constexpr float kDt = 1.f / 60.f;

struct IntegrateRig
{
    brawlerPulse::StaticDataSet      sd{};
    brawlerPulse::State              state{};
    brawlerPulse::DerivedState       derived{};
    brawlerMovementSimulation::State movementState{};

    void tick(std::uint32_t t, bool held)
    {
        SimulationComposite<brawlerPulse::State, brawlerMovementSimulation::State> composite(state, movementState);
        SimulationComposite<brawlerPulse::DerivedState> derivedComposite(std::move(derived));
        auto deps = makeDependencies<brawlerPulse::Dependencies>(composite, derivedComposite);

        brawlerPulse::PlayerInputView  pi{ held };
        brawlerPulse::IntegrationUtils utils{ t };
        brawlerPulse::AllInput         allInput{ pi, utils };

        brawlerPulse::integrate(allInput, sd, deps);
        derived = std::move(derivedComposite.edit<brawlerPulse::DerivedState>());
        state   = composite.get<brawlerPulse::State>();
    }
};

simulatableBrawler::PlayerInput packed(bool holdGuard, bool pulse)
{
    return simulatableBrawler::makeSimPlayerInput(simulatableBrawler::ContinuousInputFields{}, false, false,
        inputSequence::kNoMatch, simulatableBrawler::InputFlagFields{ .holdGuard = holdGuard, .pulse = pulse });
}

simulatableBrawler::SyncedPlayerInput withFlags(std::uint8_t flags)
{
    return brawlerTestInputs::make({ .flags = flags });
}

constexpr std::uint8_t kGuardBit = brawlerMovementSimulation::kInputFlagHoldGuard;
constexpr std::uint8_t kPulseBit = brawlerPulse::kInputFlagPulse;

struct ReportRig
{
    simulatableBrawler::StaticData              staticData;
    SimulationObjectStorage<SimulatableBrawler> storage;
    brawlerPulse::HitDetectionSystem            system;

    SimulatableBrawler& brawler(unsigned int id) { return storage.get<SimulatableBrawler>(id); }

    BodyId rootBodyId(unsigned int id) { return brawler(id).getCharacterBindings().capsuleBodyId; }

    void add(unsigned int id, const glm::vec3& position)
    {
        storage.add<SimulatableBrawler>(id, SimulatableBrawler(staticData));
        brawler(id).setCharacterBindings({ BodyId{ 100u + id } });
        brawler(id).editAllState().editState().edit<brawlerMovementSimulation::State>().bodyState.position = position;
    }

    void poseFire(unsigned int id, std::uint32_t tick, const glm::vec3& centre)
    {
        auto& pulse = brawler(id).editAllState().editState().edit<brawlerPulse::State>();
        pulse.fired     = true;
        pulse.firedTick = tick;
        pulse.centre    = centre;
    }

    const std::vector<brawlerAttack::HitEvent>& report(unsigned int firer, std::uint32_t tick)
    {
        brawler(firer).editAllState().editDerivedState().edit<brawlerAttack::ReportedHits>().events.clear();
        system.preIntegrate(SimulationTimeStep(tick, false, false, false, kDt),
            makeSystemView<brawlerPulse::HitDetectionPreIntegrate>(storage), staticData);
        return brawler(firer).getAllState().getDerivedState().get<brawlerAttack::ReportedHits>().events;
    }
};

struct Physics
{
    glm::mat4 getBodyTransform(BodyId) const              { return glm::mat4(1.f); }
    void setBodyTransform(BodyId, const glm::mat4&)       {}
    void setBodyLinearVelocity(BodyId, const glm::vec3&)  {}
    void addBodyTorque(BodyId, const glm::vec3&)          {}
    void setBodyAngularVelocity(BodyId, const glm::vec3&) {}
    void addBodyAcceleration(BodyId, const glm::vec3&)    {}
    void addBodyVelocityChange(BodyId, const glm::vec3&)  {}
    glm::vec3 getBodyInertiaTensor(BodyId) const          { return glm::vec3(1.f); }
    PhysicsBodyState captureBodyState(BodyId) const       { return PhysicsBodyState{}; }
    bool isBodyResolvable(BodyId) const                   { return true; }
};
static_assert(PhysicsBodyAdapter<Physics>);

struct Query
{
    SpatialQueryReport overlap(const std::vector<QueryVolumeId>&) const { return SpatialQueryReport{}; }
    SweepHit sweep(QueryVolumeId, const glm::mat4&, const glm::vec3&) const { return SweepHit{}; }
    void setVolumeParentTransform(QueryVolumeId, const glm::mat4&) {}
    void enableShape(ShapeId)  {}
    void disableShape(ShapeId) {}
};
static_assert(SpatialQueryAdapter<Query>);

struct PulseEngineTraits
{
    using BodyAdapter  = Physics;
    using QueryAdapter = Query;
};

using Exec = BrawlerComposition<PulseEngineTraits>::SystemsExec;

} // namespace pulseTests

TEST_CASE("PulseIntegrate.HeldAndReadyFiresAtTheMovementPosition", "[SimulatableBrawler][BrawlerPulse]")
{
    pulseTests::IntegrateRig rig;
    rig.movementState.bodyState.position = glm::vec3(1.f, 2.f, 3.f);

    rig.tick(10u, true);
    CHECK(rig.derived.firedThisTick);
    CHECK(rig.state.fired);
    CHECK(rig.state.firedTick == 10u);
    CHECK(rig.state.centre == glm::vec3(1.f, 2.f, 3.f));
    CHECK(rig.state.readyTick == 10u + rig.sd.cooldownTicks);

    rig.tick(11u, false);
    CHECK_FALSE(rig.derived.firedThisTick);
    CHECK(rig.state.firedTick == 10u);
}

TEST_CASE("PulseIntegrate.NotHeldItDoesNotFire", "[SimulatableBrawler][BrawlerPulse]")
{
    pulseTests::IntegrateRig rig;
    rig.tick(10u, false);
    CHECK_FALSE(rig.derived.firedThisTick);
    CHECK_FALSE(rig.state.fired);
    CHECK(rig.state.readyTick == 0u);
}

TEST_CASE("PulseIntegrate.HeldDuringTheCooldownItDoesNotFire", "[SimulatableBrawler][BrawlerPulse]")
{
    pulseTests::IntegrateRig rig;
    rig.tick(10u, true);
    REQUIRE(rig.derived.firedThisTick);

    rig.movementState.bodyState.position = glm::vec3(4.f, 0.f, 0.f);
    std::uint32_t fires = 0u;
    for (std::uint32_t t = 11u; t < 10u + rig.sd.cooldownTicks; ++t)
    {
        rig.tick(t, true);
        fires += rig.derived.firedThisTick ? 1u : 0u;
    }
    CHECK(fires == 0u);
    CHECK(rig.state.firedTick == 10u);
    CHECK(rig.state.centre == glm::vec3(0.f));
}

TEST_CASE("PulseIntegrate.HeldAtExactlyTheReadyTickItFiresAgain", "[SimulatableBrawler][BrawlerPulse]")
{
    pulseTests::IntegrateRig rig;
    rig.tick(10u, true);
    const std::uint32_t ready = rig.state.readyTick;
    REQUIRE(ready == 70u);

    rig.movementState.bodyState.position = glm::vec3(4.f, 0.f, 0.f);
    rig.tick(ready - 1u, true);
    CHECK_FALSE(rig.derived.firedThisTick);
    rig.tick(ready, true);
    CHECK(rig.derived.firedThisTick);
    CHECK(rig.state.firedTick == ready);
    CHECK(rig.state.centre == glm::vec3(4.f, 0.f, 0.f));
    CHECK(rig.state.readyTick == ready + rig.sd.cooldownTicks);
}

TEST_CASE("PulseInput.ThePackerSetsBitOneForPulseAndBitZeroForGuard", "[SimulatableBrawler][BrawlerPulse]")
{
    using namespace pulseTests;
    CHECK(packed(false, false).flags == 0u);
    CHECK(packed(true, false).flags == kGuardBit);
    CHECK(packed(false, true).flags == kPulseBit);
    CHECK(packed(true, true).flags == (kGuardBit | kPulseBit));
    CHECK(kPulseBit == (1u << 1));
}

TEST_CASE("PulseInput.TheViewReadsBitOneOnly", "[SimulatableBrawler][BrawlerPulse]")
{
    using namespace pulseTests;
    CHECK_FALSE(brawlerPulse::PlayerInputView::from(withFlags(0u)).held);
    CHECK_FALSE(brawlerPulse::PlayerInputView::from(withFlags(kGuardBit)).held);
    CHECK(brawlerPulse::PlayerInputView::from(withFlags(kPulseBit)).held);
    CHECK(brawlerPulse::PlayerInputView::from(withFlags(kGuardBit | kPulseBit)).held);
}

TEST_CASE("PulseReport.TheEventCarriesPulsesReactionDirectionAndAttackId", "[SimulatableBrawler][BrawlerPulse]")
{
    pulseTests::ReportRig rig;
    rig.add(1u, glm::vec3(0.f));
    rig.add(2u, glm::vec3(0.f, 5.f, -1.f));
    rig.poseFire(1u, 5u, glm::vec3(0.f));

    const auto& events = rig.report(1u, 6u);
    REQUIRE(events.size() == 1u);
    const brawlerAttack::HitEvent& event = events[0];
    CHECK(event.targetRootBodyId.value == rig.rootBodyId(2u).value);
    CHECK(event.spec.kind == rig.staticData.m_pulse.reaction.kind);
    CHECK(event.spec.knockbackSpeed == rig.staticData.m_pulse.reaction.knockbackSpeed);
    CHECK(event.spec.lockoutDuration == rig.staticData.m_pulse.reaction.lockoutDuration);
    CHECK(event.spec.sameTickPrecedence == rig.staticData.m_pulse.reaction.sameTickPrecedence);
    CHECK(event.directionXY == simFrame::planar(simFrame::kForward));
    CHECK(event.directionWorld == simFrame::kForward);
    CHECK(event.attackId == brawlerPulse::kAttackIds.first);
}

TEST_CASE("PulseReport.OnlyTheTickAfterTheFireReports", "[SimulatableBrawler][BrawlerPulse]")
{
    pulseTests::ReportRig rig;
    rig.add(1u, glm::vec3(0.f));
    rig.add(2u, glm::vec3(0.f, 0.f, -1.f));
    rig.poseFire(1u, 5u, glm::vec3(0.f));

    CHECK(rig.report(1u, 5u).empty());
    CHECK(rig.report(1u, 6u).size() == 1u);
    CHECK(rig.report(1u, 7u).empty());
}

TEST_CASE("PulseReport.AHitOnTheFirerIsNotReported", "[SimulatableBrawler][BrawlerPulse]")
{
    pulseTests::ReportRig rig;
    rig.add(1u, glm::vec3(0.f));
    rig.add(2u, glm::vec3(0.f, 0.f, -1.f));
    rig.poseFire(1u, 5u, glm::vec3(0.f));

    const auto& events = rig.report(1u, 6u);
    REQUIRE(events.size() == 1u);
    CHECK(events[0].targetRootBodyId.value == rig.rootBodyId(2u).value);
}

TEST_CASE("PulseReport.AFireWithNoOneInRangeReportsNothing", "[SimulatableBrawler][BrawlerPulse]")
{
    pulseTests::ReportRig rig;
    rig.add(1u, glm::vec3(0.f));
    rig.add(2u, glm::vec3(0.f, 0.f, -5.f));
    rig.poseFire(1u, 5u, glm::vec3(0.f));

    CHECK(rig.report(1u, 6u).empty());

    rig.brawler(2u).editAllState().editState().edit<brawlerMovementSimulation::State>().bodyState.position =
        glm::vec3(0.f, 0.f, -1.f);
    CHECK(rig.report(1u, 6u).size() == 1u);
}

TEST_CASE("PulseDetection.AFireHitsTheOthersInItsHorizontalRadiusThroughRouting", "[SimulatableBrawler][BrawlerPulse]")
{
    using namespace pulseTests;

    simulatableBrawler::StaticData staticData;
    staticData.m_movementStaticData.drivesBody = false;
    SimulationObjectStorage<SimulatableBrawler> storage;
    Physics phys;
    Query   query;
    Exec    exec(systemsFromServices, phys, query);
    const auto brawler = [&storage](unsigned int id) -> SimulatableBrawler& { return storage.get<SimulatableBrawler>(id); };

    const float radius = staticData.m_pulse.radius;
    REQUIRE(radius == 3.f);
    constexpr unsigned int kA = 1u, kB = 2u, kC = 3u, kOnRadius = 4u, kJustBelow = 5u, kJustAbove = 6u;
    const std::vector<std::pair<unsigned int, glm::vec3>> placed = {
        { kA, glm::vec3(0.f) },
        { kB, glm::vec3(0.f, 5.f, -1.f) },
        { kC, glm::vec3(0.f, 0.f, 5.f) },
        { kOnRadius, glm::vec3(0.f, 0.f, -radius) },
        { kJustBelow, glm::vec3(std::nextafter(radius, 0.f), 0.f, 0.f) },
        { kJustAbove, glm::vec3(-std::nextafter(radius, 4.f), 0.f, 0.f) },
    };
    for (const auto& [id, position] : placed)
    {
        storage.add<SimulatableBrawler>(id, SimulatableBrawler(staticData));
        brawler(id).setCharacterBindings({ BodyId{ 100u + id } });
        brawler(id).editAllState().editState().edit<brawlerMovementSimulation::State>().bodyState.position = position;
    }
    for (const auto& entry : placed)
        exec.notifyCharacterRegistered(entry.first, storage, staticData, /*isAuthority*/ true);

    const auto integrateAll = [&](std::uint32_t tick, unsigned int firer)
    {
        const SimulationTimeStep step(tick, false, false, false, kDt);
        exec.firePreIntegrate(step, storage, staticData, true);
        for (const auto& entry : placed)
            brawler(entry.first).integrate(step,
                brawlerTestInputs::make({ .flags = entry.first == firer ? kPulseBit : std::uint8_t{ 0u } }),
                phys, query, staticData);
    };

    integrateAll(1u, kA);
    const auto& pulse = brawler(kA).getAllState().getState().get<brawlerPulse::State>();
    REQUIRE(pulse.fired);
    REQUIRE(pulse.firedTick == 1u);
    for (const auto& [id, position] : placed)
        REQUIRE(brawler(id).getAllState().getState().get<brawlerMovementSimulation::State>().bodyState.position == position);

    integrateAll(2u, 0u);

    const auto inbound = [&](unsigned int id) -> const brawlerInboundHit::DerivedState& {
        return brawler(id).getAllState().getDerivedState().get<brawlerInboundHit::DerivedState>();
    };
    const auto machine = [&](unsigned int id) {
        return brawler(id).getAllState().getState().get<dAttackMachineSimulation::State>().m_currentState;
    };
    const HitReactionSpec& reaction = staticData.m_pulse.reaction;

    CHECK(inbound(kB).wasHitThisTick);
    CHECK(inbound(kB).reactionKind == reaction.kind);
    CHECK(inbound(kB).knockbackSpeed == reaction.knockbackSpeed);
    CHECK(inbound(kB).flinchDuration
        == brawlerMovement::knockbackDwell(staticData.m_movementStaticData, reaction.knockbackSpeed, reaction.lockoutDuration));
    CHECK(inbound(kB).hitDirectionXY == simFrame::planar(simFrame::kForward));
    CHECK(machine(kB) == DAttackState::HitFlinch);

    CHECK_FALSE(inbound(kC).wasHitThisTick);
    CHECK(machine(kC) != DAttackState::HitFlinch);
    CHECK_FALSE(inbound(kA).wasHitThisTick);
    CHECK(machine(kA) != DAttackState::HitFlinch);

    CHECK(inbound(kOnRadius).wasHitThisTick);
    CHECK(inbound(kJustBelow).wasHitThisTick);
    CHECK_FALSE(inbound(kJustAbove).wasHitThisTick);
}

TEST_CASE("PulseWireSize.ThePulseSlicesAndWireSyncSize", "[SimulatableBrawler][BrawlerPulse]")
{
    CHECK(brawlerPulse::wireSyncSize() == 21u);
    REQUIRE(syncSize<brawlerPulse::State>() == 21u);
}

#endif // WITH_LOW_LEVEL_TESTS
