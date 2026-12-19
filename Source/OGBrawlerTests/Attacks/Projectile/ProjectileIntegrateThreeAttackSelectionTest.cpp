// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"
#include "OGBrawler/SimulatableBrawler.h"
#include "../../BrawlerTestInputs.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
// [Task 36] InvalidAttackSequenceId / kHadoukenSequenceSentinel relocated here; this TU
// references both constants directly (transitively visible, but made explicit).
#include "OGBrawler/Attack/AttackId.h"
// [Task 35] CharacterBindings relocated here; the fake-bindings construction sites below
// (brace-init via setCharacterBindings) construct it directly.
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
#include "OGSimulation/PhysicsBodyAdapter.h"
#include "OGSimulation/SpatialQueryAdapter.h"
#include "OGSimulation/PhysicsBodyState.h"
#include "OGSimulation/QueryGeometry.h"
#include "OGSimulation/SpatialQueryResult.h"
// [og-netcode-v2-field-defects task 7] The log-attribution case captures the OGBLOG_G sink;
// [task 16] and drives the real integration executor, which opens the (id, tick) log scope.
#include "OGBrawler/OGBrawlerLog.h"
#include "OGSimulation/SimulationIntegrationExecutor.h"
#include "OGSimulation/SimulationObjectStorage.h"
#include "OGSimulation/SimulationFrame.h"
#include <unordered_map>
#include <string>
#include <utility>
#include <vector>

// ---------------------------------------------------------------------------
// Reuse the mock adapters from SimulatableBrawlerTest.cpp via local redeclaration.
// These are structurally identical — kept in this TU to avoid a shared header.
// ---------------------------------------------------------------------------
namespace integrate3tests
{
namespace
{

struct MockPhysicsAdapter
{
    glm::vec3 lastSetLinearVelocity{0.f};
    PhysicsBodyState capturedState{};

    // [Task 33] The machine sim's Hadouken trigger now resolves the parent capsule position
    // on-demand via getBodyTransform(characterBindings.capsuleBodyId). By default every body
    // resolves to identity (origin), preserving the pre-T33 behaviour where parentPosition was
    // the origin. A test can opt in to a non-origin capsule by setting capsuleBodyId +
    // capsuleTransform; only that exact id then returns the special transform.
    BodyId capsuleBodyId{0};
    glm::mat4 capsuleTransform{1.f};

    glm::mat4 getBodyTransform(BodyId id) const
    {
        if (capsuleBodyId.value != 0 && id == capsuleBodyId)
            return capsuleTransform;
        return glm::mat4(1.f);
    }
    void setBodyTransform(BodyId, const glm::mat4&) {}
    void addBodyTorque(BodyId, const glm::vec3&) {}
    void setBodyAngularVelocity(BodyId, const glm::vec3&) {}
    void setBodyLinearVelocity(BodyId, const glm::vec3& v) { lastSetLinearVelocity = v; }
    // Task 3b force seam. No-op: this task adds the capability only; task 12's
    // movement-sim tests are the ones that record these calls.
    void addBodyAcceleration(BodyId, const glm::vec3&) {}
    void addBodyVelocityChange(BodyId, const glm::vec3&) {}
    glm::vec3 getBodyInertiaTensor(BodyId) const { return glm::vec3(1.f); }
    PhysicsBodyState captureBodyState(BodyId) const { return PhysicsBodyState{}; }
};

static_assert(PhysicsBodyAdapter<MockPhysicsAdapter>);

struct MockSpatialQueryAdapter
{
    SpatialQueryReport overlap(const std::vector<QueryVolumeId>&) const { return {}; }
    // Task 7 sweep seam. No-op: this task adds the capability only; task 12's
    // movement-sim tests are the ones that script sweeps and record these calls.
    SweepHit sweep(QueryVolumeId, const glm::mat4&, const glm::vec3&) const { return SweepHit{}; }
    void setVolumeParentTransform(QueryVolumeId, const glm::mat4&) {}
    void enableShape(ShapeId) {}
    void disableShape(ShapeId) {}
};

static_assert(SpatialQueryAdapter<MockSpatialQueryAdapter>);

} // namespace
} // namespace integrate3tests

// ---------------------------------------------------------------------------
// [Task 25] Hadouken commitment duration
// ---------------------------------------------------------------------------

TEST_CASE("DAttack.Integrate3.HadoukenCommitmentHoldsAttackingState", "[DAttack][Hadouken]")
{
    using namespace integrate3tests;

    // Regression for the PIE-found "Hadouken + immediate normal swing" bug (T25).
    // Without a commitment window the machine fires the Hadouken on tick T, drops back to
    // Idle on tick T+1 (the swing's sub-simulation early-returns on the sentinel, leaving currenSequenceId ==
    // InvalidAttackSequenceId), and a still-held attack button chains a normal swing on T+2.
    // The kHadoukenCommitmentSeconds gate must keep the machine in the Hadouken-Attacking
    // state (sentinel active) for the full commitment window before the normal exit fires.

    simulatableBrawler::StaticData staticData;
    SimulatableBrawler character(staticData);
    character.setCharacterBindings({ BodyId{1} }); // [Task 33] fake bindings; mock → origin
    MockPhysicsAdapter physAdapter;
    MockSpatialQueryAdapter queryAdapter;

    const glm::vec3 aim = glm::normalize(glm::vec3(0.f, 0.f, -1.f));
    const float dt = 1.f / 60.f;

    // Drive one composite tick with attackLeft held and the given matcher result, returning
    // the machine sub-state afterwards. Same construction path as integrateOnce(), but reuses
    // the SAME character across ticks so m_timeInCurrentState accumulates.
    auto runTick = [&](unsigned int tick, uint32_t triggeredActionId, bool attackLeft)
    {
        simulatableBrawler::PlayerInput input = brawlerTestInputs::make({
            .aimDirection       = aim,
            .attackLeft         = attackLeft,
            .moveDirectionWorld = aim,
            .triggeredActionId  = triggeredActionId });

        SimulationTimeStep step(tick, false, false, false, dt);
        character.integrate(step, input, physAdapter, queryAdapter, staticData);
        return character.getAllState().getState().get<dAttackMachineSimulation::State>();
    };

    // Tick 0 — matcher reports the completed Hadouken (rising edge) with attackLeft held.
    auto state = runTick(0u, inputSequence::kHadoukenActionId, /*attackLeft*/ true);
    REQUIRE(state.m_currentState == DAttackState::Attacking);
    REQUIRE(state.m_activeAttackSequence == kHadoukenSequenceSentinel);

    // Ticks 1..15 — attackLeft STILL held but no new rising edge (triggeredActionId 0).
    // 15 * dt = 0.25 s < kHadoukenCommitmentSeconds (0.3 s before og-attackstatetransition-cleanup
    // task 4, 0.875 s since it, 0.74167 s since its task 6): the machine must stay committed to the
    // Hadouken-Attacking state and must NOT exit to Idle or chain a normal swing.
    for (unsigned int tick = 1; tick <= 15; ++tick)
    {
        state = runTick(tick, 0u, /*attackLeft*/ true);
        INFO("commitment tick " << tick << " (t=" << tick * dt << "s)");
        REQUIRE(state.m_currentState == DAttackState::Attacking);
        REQUIRE(state.m_activeAttackSequence == kHadoukenSequenceSentinel);
    }

    // Past the commitment window the normal exit gate is allowed to fire. Keep attackLeft held
    // and run further ticks; the machine must leave the Hadouken-Attacking state (sentinel
    // cleared) — landing in Idle or chaining a normal swing is both acceptable.
    bool leftSentinel = false;
    for (unsigned int tick = 16; tick <= 80 && !leftSentinel; ++tick)
    {
        state = runTick(tick, 0u, /*attackLeft*/ true);
        if (state.m_activeAttackSequence != kHadoukenSequenceSentinel)
        {
            leftSentinel = true;
        }
    }
    REQUIRE(leftSentinel);
}

// ---------------------------------------------------------------------------
// [Task 33] CharacterBindings sources the Hadouken spawn position
// ---------------------------------------------------------------------------

TEST_CASE("DAttack.Integrate3.MachineHadoukenUsesCharacterBindings", "[DAttack][Hadouken]")
{
    using namespace integrate3tests;

    // Proves the T33 plumbing: the Hadouken projectile spawn position is derived from the
    // parent capsule transform resolved on-demand via CharacterBindings.capsuleBodyId — NOT
    // from a pre-resolved IntegrationUtils value. Point the mock's capsule body at a non-origin
    // transform and confirm the spawn position picks it up: spawnPos == capsulePos +
    // aimXY*spawnForwardOffset + (0,0,spawnHeightOffset).

    simulatableBrawler::StaticData staticData;
    SimulatableBrawler character(staticData);

    const BodyId capsuleId{7};
    character.setCharacterBindings({ capsuleId });

    MockPhysicsAdapter physAdapter;
    physAdapter.capsuleBodyId   = capsuleId;
    physAdapter.capsuleTransform = glm::mat4(1.f);
    const glm::vec3 capsulePos = glm::vec3(0.2f, 0.3f, -0.1f);
    physAdapter.capsuleTransform[3] = glm::vec4(capsulePos, 1.f);

    MockSpatialQueryAdapter queryAdapter;

    const glm::vec3 aim = glm::normalize(glm::vec3(0.f, 0.f, -1.f));
    simulatableBrawler::PlayerInput input = brawlerTestInputs::make({
        .aimDirection       = aim,
        .moveDirectionWorld = aim,
        // triggeredActionId = kHadoukenActionId fires the machine's Hadouken trigger block.
        .triggeredActionId  = inputSequence::kHadoukenActionId });

    // Drive at a non-zero tick so the spawned slot's spawnTick (== currentTick) is non-zero
    // (spawnTick 0 reads as a free slot). The projectile sub-sim runs after the machine in the
    // composite and CONSUMES the spawn request, so we assert against the spawned slot, not the IC.
    SimulationTimeStep step(5u, false, false, false, 1.f / 60.f);
    character.integrate(step, input, physAdapter, queryAdapter, staticData);

    const auto& projState =
        character.getAllState().getState().get<brawlerProjectileSimulation::State>();
    REQUIRE(projState.slots[0].spawnTick == 5u); // spawned this tick

    // spawnPos == capsulePos + aimXY*spawnForwardOffset + (0,0,spawnHeightOffset), with capsulePos
    // sourced from getBodyTransform(characterBindings.capsuleBodyId) — the T33 plumbing under test.
    const glm::vec3 expectedSpawn =
        capsulePos
        + glm::vec3(0.f, 0.f, -1.f) * staticData.m_projectileStaticData.spawnForwardOffset
        + simFrame::withHeight(glm::vec3(0.f), staticData.m_projectileStaticData.spawnHeightOffset);
    REQUIRE(projState.slots[0].spawnPos.x == Catch::Approx(expectedSpawn.x));
    REQUIRE(projState.slots[0].spawnPos.y == Catch::Approx(expectedSpawn.y));
    REQUIRE(projState.slots[0].spawnPos.z == Catch::Approx(expectedSpawn.z));
}


#endif // WITH_LOW_LEVEL_TESTS
