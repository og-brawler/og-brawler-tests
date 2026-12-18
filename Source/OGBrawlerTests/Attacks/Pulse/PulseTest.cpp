// SPDX-License-Identifier: BUSL-1.1
// docs/PulseTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "catch_amalgamated.hpp"
#include "OGBrawler/Attack/BrawlerInboundHit.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/Attack/HitEvent.h"
#include "OGBrawler/Attacks/Pulse/PulseHitDetectionSystem.h"
#include "OGBrawler/Attacks/Pulse/PulseSimulation.h"
#include "OGBrawler/BrawlerInputPackaging.h"
#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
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
#include "../../BrawlerTestInputs.h"
#include "../../GoldenTrace/GoldenTraceScenario.h"
#include "../../GoldenTrace/GoldenTraceScene.h"

namespace pulseTests
{

constexpr float kDt = 1.f / 60.f;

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
    SpatialQueryReport scripted;
    glm::mat4 placedAt{ 0.f };

    SpatialQueryReport overlap(const std::vector<QueryVolumeId>&) const { return scripted; }
    SweepHit sweep(QueryVolumeId, const glm::mat4&, const glm::vec3&) const { return SweepHit{}; }
    void setVolumeParentTransform(QueryVolumeId, const glm::mat4& transform) { placedAt = transform; }
    void enableShape(ShapeId)  {}
    void disableShape(ShapeId) {}
};
static_assert(SpatialQueryAdapter<Query>);

struct IntegrateRig
{
    brawlerPulse::StaticDataSet      sd{};
    brawlerPulse::State              state{};
    brawlerPulse::DerivedState       derived{};
    brawlerMovementSimulation::State movementState{};
    Physics                          phys;
    PhysicsRuntimeBindings           bindings{};

    void tick(std::uint32_t t, bool held)
    {
        SimulationComposite<brawlerPulse::State, brawlerMovementSimulation::State> composite(state, movementState);
        SimulationComposite<brawlerPulse::DerivedState> derivedComposite(std::move(derived));
        auto deps = makeDependencies<brawlerPulse::Dependencies>(composite, derivedComposite);

        brawlerPulse::PlayerInputView            pi{ held };
        brawlerPulse::IntegrationUtils<Physics>  utils{ t, phys };
        brawlerPulse::AllInput<Physics>          allInput{ pi, utils };

        brawlerPulse::integrate(allInput, sd, deps, bindings);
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
    simulatableBrawler::StaticData                      staticData;
    SimulationObjectStorage<SimulatableBrawler>         storage;
    Physics                                             phys;
    Query                                               query;
    brawlerPulse::HitDetectionSystem<Physics, Query>    system{ phys, query };

    SimulatableBrawler& brawler(unsigned int id) { return storage.get<SimulatableBrawler>(id); }

    BodyId rootBodyId(unsigned int id) { return brawler(id).getCharacterBindings().capsuleBodyId; }

    void add(unsigned int id)
    {
        storage.add<SimulatableBrawler>(id, SimulatableBrawler(staticData));
        brawler(id).setCharacterBindings({ BodyId{ 100u + id } });
        brawler(id).editPhysicsComposite().edit<brawlerPulse::PhysicsDeclaration>().bindings.queryVolumeIds = { QueryVolumeId{ id } };
    }

    void poseFire(unsigned int id, std::uint32_t tick, const glm::vec3& centre)
    {
        auto& pulse = brawler(id).editAllState().editState().edit<brawlerPulse::State>();
        pulse.fired     = true;
        pulse.firedTick = tick;
        pulse.centre    = centre;
    }

    void scriptHits(const std::vector<std::pair<unsigned int, glm::vec3>>& hits)
    {
        query.scripted.hits.clear();
        for (const auto& [id, position] : hits)
            query.scripted.hits.push_back(
                SpatialQueryHit{ position, BodyId{}, rootBodyId(id), CollisionCategories::single(collisionCategory::body) });
    }

    const std::vector<brawlerAttack::HitEvent>& report(unsigned int firer, std::uint32_t tick)
    {
        brawler(firer).editAllState().editDerivedState().edit<brawlerAttack::ReportedHits>().events.clear();
        system.preIntegrate(SimulationTimeStep(tick, false, false, false, kDt),
            makeSystemView<brawlerPulse::HitDetectionPreIntegrate>(storage), staticData);
        return brawler(firer).getAllState().getDerivedState().get<brawlerAttack::ReportedHits>().events;
    }
};

constexpr std::uint32_t kFireTick = 3u;
constexpr float kSpawnHeight = 1.5f;

constexpr glm::vec3 at(float x, float y, float z) { return glm::vec3(x, kSpawnHeight + y, z); }

template <typename LayoutT>
struct Scenario
{
    static constexpr const char* kGenerator = "PulseTest";
    static constexpr float kDtSeconds = goldenTraceScenario::kDtSeconds;
    static constexpr uint32_t kScenarioTicks = 8u;

    static bool isSampleTick(uint32_t) { return false; }
    static StaticWorldDescription statics() { return StaticWorldDescription{}; }
    static simulatableBrawler::StaticData staticData(float gravityScale) { return goldenTraceScenario::scenarioStaticData(gravityScale); }
    static simulatableBrawler::PlayerInput inputAt(unsigned int characterId, uint32_t tick)
    {
        return packed(false, characterId == LayoutT::kFirer && tick == kFireTick);
    }
    static std::span<const goldenTraceScene::Character> characters() { return LayoutT::kCharacters; }
    static std::span<const goldenTraceScene::SpawnPoint> spawnTable() { return LayoutT::kSpawnTable; }
    static std::span<const goldenTraceScene::Teleport> teleports() { return LayoutT::kTeleports; }
};

constexpr unsigned int kA = 1u, kB = 2u, kC = 3u, kAbove = 4u, kInside = 5u, kOutside = 6u;

struct SphereLayout
{
    static constexpr unsigned int kFirer = kA;
    static constexpr goldenTraceScene::Character kCharacters[] = {
        { kA, 0u, "A.", at(0.f, 0.f, 0.f) },
        { kB, 1u, "B.", at(2.f, 0.f, 0.f) },
        { kC, 2u, "C.", at(0.f, 0.f, 5.f) },
        { kAbove, 3u, "Above.", at(0.f, 4.f, 0.f) },
        { kInside, 4u, "Inside.", at(0.f, 0.f, -2.9f) },
        { kOutside, 5u, "Outside.", at(-3.7f, 0.f, 0.f) } };
    static constexpr goldenTraceScene::SpawnPoint kSpawnTable[] = { { 0u, at(0.f, 0.f, 0.f) }, { 1u, at(2.f, 0.f, 0.f) },
        { 2u, at(0.f, 0.f, 5.f) }, { 3u, at(0.f, 4.f, 0.f) }, { 4u, at(0.f, 0.f, -2.9f) }, { 5u, at(-3.7f, 0.f, 0.f) } };
    static constexpr std::span<const goldenTraceScene::Teleport> kTeleports{};
};

struct FollowLayout
{
    static constexpr unsigned int kFirer = kA;
    static constexpr goldenTraceScene::Character kCharacters[] = {
        { kA, 0u, "A.", at(0.f, 0.f, 0.f) },
        { kB, 1u, "B.", at(2.f, 0.f, 0.f) } };
    static constexpr goldenTraceScene::SpawnPoint kSpawnTable[] = { { 0u, at(0.f, 0.f, 0.f) }, { 1u, at(2.f, 0.f, 0.f) } };
    static constexpr goldenTraceScene::Teleport kTeleportList[] = { { kA, 6u, at(1.f, 0.5f, -2.f) } };
    static constexpr std::span<const goldenTraceScene::Teleport> kTeleports{ kTeleportList };
};

template <typename LayoutT>
struct World
{
    goldenTraceScene::Scene<Scenario<LayoutT>> scene{ std::nullopt, 0.f };

    SimulatableBrawler& brawler(unsigned int id) { return scene.storage.template get<SimulatableBrawler>(id); }
    const PhysicsRuntimeBindings& emitter(unsigned int id)
    {
        return brawler(id).getPhysicsComposite().template get<brawlerPulse::PhysicsDeclaration>().bindings;
    }
    glm::vec3 position(BodyId body) const { return glm::vec3(scene.bodies.getBodyTransform(body)[3]); }
    glm::vec3 capsule(unsigned int id) { return position(emitter(id).parentBodyId); }
    const brawlerInboundHit::DerivedState& inbound(unsigned int id)
    {
        return brawler(id).getAllState().getDerivedState().template get<brawlerInboundHit::DerivedState>();
    }
    DAttackState machine(unsigned int id)
    {
        return brawler(id).getAllState().getState().template get<dAttackMachineSimulation::State>().m_currentState;
    }
    const brawlerPulse::State& pulse(unsigned int id)
    {
        return brawler(id).getAllState().getState().template get<brawlerPulse::State>();
    }
    void stepThrough(uint32_t lastTick)
    {
        for (uint32_t tick = m_nextTick; tick <= lastTick; ++tick)
            scene.step(tick);
        m_nextTick = lastTick + 1u;
    }

private:
    uint32_t m_nextTick = 1u;
};

bool near(const glm::vec3& a, const glm::vec3& b) { return glm::length(a - b) < 1e-4f; }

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
    rig.add(1u);
    rig.add(2u);
    const glm::vec3 centre(1.f, 0.f, 2.f);
    rig.poseFire(1u, 5u, centre);
    rig.scriptHits({ { 2u, centre + glm::vec3(0.f, 5.f, -1.f) } });

    const auto& events = rig.report(1u, 6u);
    CHECK(rig.query.placedAt[3] == glm::vec4(centre, 1.f));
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
    rig.add(1u);
    rig.add(2u);
    rig.poseFire(1u, 5u, glm::vec3(0.f));
    rig.scriptHits({ { 2u, glm::vec3(0.f, 0.f, -1.f) } });

    CHECK(rig.report(1u, 5u).empty());
    CHECK(rig.report(1u, 6u).size() == 1u);
    CHECK(rig.report(1u, 7u).empty());
}

TEST_CASE("PulseReport.AHitOnTheFirerIsNotReported", "[SimulatableBrawler][BrawlerPulse]")
{
    pulseTests::ReportRig rig;
    rig.add(1u);
    rig.add(2u);
    rig.poseFire(1u, 5u, glm::vec3(0.f));
    rig.scriptHits({ { 1u, glm::vec3(0.f) }, { 2u, glm::vec3(0.f, 0.f, -1.f) } });

    const auto& events = rig.report(1u, 6u);
    REQUIRE(events.size() == 1u);
    CHECK(events[0].targetRootBodyId.value == rig.rootBodyId(2u).value);
}

TEST_CASE("PulseReport.OneEventPerRootInAscendingRootOrder", "[SimulatableBrawler][BrawlerPulse]")
{
    pulseTests::ReportRig rig;
    rig.add(1u);
    rig.add(2u);
    rig.add(3u);
    rig.poseFire(1u, 5u, glm::vec3(0.f));
    rig.scriptHits({ { 3u, glm::vec3(1.f, 0.f, 0.f) }, { 2u, glm::vec3(0.f, 0.f, -1.f) }, { 3u, glm::vec3(-1.f, 0.f, 0.f) } });

    const auto& events = rig.report(1u, 6u);
    REQUIRE(events.size() == 2u);
    CHECK(events[0].targetRootBodyId.value == rig.rootBodyId(2u).value);
    CHECK(events[1].targetRootBodyId.value == rig.rootBodyId(3u).value);
    CHECK(events[1].directionWorld == glm::vec3(1.f, 0.f, 0.f));
}

TEST_CASE("PulseBody.TheEmitterIsASphereThatCollidesWithNothingAndQueriesBodies", "[SimulatableBrawler][BrawlerPulse]")
{
    const PhysicalObjectDescriptor& descriptor = brawlerPulse::PhysicsDeclaration::descriptor();
    CHECK(std::string(brawlerPulse::PhysicsDeclaration::name) == "PulseEmitter");
    CHECK_FALSE(descriptor.body.enableGravity);
    REQUIRE(descriptor.shapes.size() == 1u);
    REQUIRE(std::holds_alternative<SphereGeometry>(descriptor.shapes[0].geometry));
    CHECK(std::get<SphereGeometry>(descriptor.shapes[0].geometry).radius == 0.25f);
    CHECK(descriptor.shapes[0].categories.bits == CollisionCategories::single(collisionCategory::pulse).bits);
    CHECK(descriptor.shapes[0].blockingCategories.bits == 0u);

    const brawlerPulse::StaticDataSet sd{};
    const std::vector<QueryVolumeDescriptor> volumes = brawlerPulse::PhysicsDeclaration::queryVolumes(sd);
    REQUIRE(volumes.size() == 1u);
    REQUIRE(std::holds_alternative<SphereGeometry>(volumes[0].geometry));
    CHECK(std::get<SphereGeometry>(volumes[0].geometry).radius == sd.radius);
    CHECK(volumes[0].searchCategories.bits == CollisionCategories::single(collisionCategory::body).bits);
    CHECK(volumes[0].traceCategory == collisionCategory::queryRouting);
    CHECK(brawlerPulse::PhysicsDeclaration::attachmentOffset(sd) == glm::vec3(0.f));
}

TEST_CASE("PulseBody.AfterEachIntegrateTheEmitterSitsAtTheCapsule", "[SimulatableBrawler][BrawlerPulse]")
{
    using namespace pulseTests;
    World<FollowLayout> world;
    REQUIRE(world.emitter(kA).ownBodyId != world.emitter(kA).parentBodyId);
    REQUIRE(world.emitter(kA).parentBodyId == world.brawler(kA).getCharacterBindings().capsuleBodyId);

    for (uint32_t tick = 2u; tick <= 8u; ++tick)
    {
        world.stepThrough(tick);
        INFO("tick " << tick);
        CHECK(near(world.position(world.emitter(kA).ownBodyId), world.capsule(kA)));
        CHECK(near(world.pulse(kA).bodyState.position, world.capsule(kA)));
    }
    CHECK(near(world.capsule(kA), FollowLayout::kTeleportList[0].to));
}

TEST_CASE("PulseDetection.AFireHitsTheBodiesInItsSphereThroughRouting", "[SimulatableBrawler][BrawlerPulse]")
{
    using namespace pulseTests;
    World<SphereLayout> world;

    world.stepThrough(kFireTick);
    for (const goldenTraceScene::Character& character : SphereLayout::kCharacters)
        REQUIRE(near(world.capsule(character.id), character.spawn));
    REQUIRE(world.pulse(kA).fired);
    REQUIRE(world.pulse(kA).firedTick == kFireTick);
    REQUIRE(near(world.pulse(kA).centre, at(0.f, 0.f, 0.f)));

    world.stepThrough(kFireTick + 1u);

    const HitReactionSpec& reaction = world.scene.staticData.m_pulse.reaction;
    CHECK(world.inbound(kB).wasHitThisTick);
    CHECK(world.inbound(kB).reactionKind == reaction.kind);
    CHECK(world.inbound(kB).knockbackSpeed == reaction.knockbackSpeed);
    CHECK(glm::length(world.inbound(kB).hitDirectionXY - simFrame::planar(glm::vec3(1.f, 0.f, 0.f))) < 1e-4f);
    CHECK(world.machine(kB) == DAttackState::HitFlinch);
    CHECK(world.inbound(kInside).wasHitThisTick);

    CHECK_FALSE(world.inbound(kA).wasHitThisTick);
    CHECK_FALSE(world.inbound(kC).wasHitThisTick);
    CHECK_FALSE(world.inbound(kAbove).wasHitThisTick);
    CHECK_FALSE(world.inbound(kOutside).wasHitThisTick);
    CHECK(world.machine(kA) != DAttackState::HitFlinch);
}

TEST_CASE("PulseDetection.TheQueryIsAroundTheCentreNotTheEmittersLaterPose", "[SimulatableBrawler][BrawlerPulse]")
{
    using namespace pulseTests;
    World<FollowLayout> world;

    world.stepThrough(kFireTick);
    REQUIRE(world.pulse(kA).firedTick == kFireTick);

    glm::mat4 away(1.f);
    away[3] = glm::vec4(at(20.f, 0.f, 0.f), 1.f);
    world.scene.bodies.setBodyTransform(world.emitter(kA).parentBodyId, away);
    world.scene.bodies.setBodyTransform(world.emitter(kA).ownBodyId, away);
    REQUIRE(near(world.position(world.emitter(kA).ownBodyId), at(20.f, 0.f, 0.f)));

    world.stepThrough(kFireTick + 1u);
    CHECK(world.inbound(kB).wasHitThisTick);
    CHECK_FALSE(world.inbound(kA).wasHitThisTick);
}

TEST_CASE("PulseWireSize.ThePulseSlicesAndWireSyncSize", "[SimulatableBrawler][BrawlerPulse]")
{
    CHECK(brawlerPulse::wireSyncSize() == 21u);
    REQUIRE(syncSize<brawlerPulse::State>() == 21u);
}

#endif // WITH_LOW_LEVEL_TESTS
