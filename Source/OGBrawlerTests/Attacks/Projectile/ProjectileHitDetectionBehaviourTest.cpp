// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

// ============================================================================
// BEHAVIOUR OF PROJECTILE DETECTION AS A SYSTEM, AND OF THE REDUCTION'S POSITION IN THE TICK
// [og-netcode-v2-field-defects task 9, second review: impl/review_defect_9_behaviour.md]
// [og-netcode-v2-field-defects task 20: detection + routing moved to preIntegrate(T+1)]
// [og-brawler-feature-separation task A24b: split by attack; this file holds the projectile's cases]
//
//   1. A replay anchored at the END of tick T recomputes every inbound signal T produced. Task 9
//      left the guard-block bit on the off-wire inbound slice, written by a post-integrate pass
//      of T, so a replay starting at T+1 read the frontier's stale slice (review F7, reproduced).
//      The same hole was older for wasHitThisTick (since T3) and wasProjectileBlockedThisTick
//      (T15). Task 20 moved detection and routing to preIntegrate(T+1): the signal is produced and
//      consumed inside T+1, from the restored end-of-T state, on the live path and the replay alike.
//      Three cases, one per signal; this file holds the third (1c), and the other two moved with the
//      other attack's cases (og-brawler-feature-separation task A24b). Each was RED on the
//      pre-task-20 tree (impl_notes_defect_20.md).
//      [og-attackstatetransition-cleanup task 4] wasProjectileBlockedThisTick left the slice: a
//      blocked projectile no longer recoils its shooter. Its case (1c) now pins that the replay
//      re-detects the block, i.e. ends the slot with endReason 4 on T+1 exactly as live did.
//
// THE RIG'S TICK BOUNDARY. `step(t)` is integrateAll(t), firePostIntegrate(t), then the NEXT
// step's firePreIntegrate(t+1) -- production order, cut after the reduction over t so a sample
// taken after step(t) sees what the machine reads on t+1. A replay anchored at the end of T
// restores the wire State, then calls reduce(T+1) (the replay's own first preIntegrate) and
// step(T+1). On the pre-task-20 tree reduce() is an empty hook and the rig runs exactly what
// that tree ran.
// The shot's contact is SCHEDULED (`projectileOverlapsTarget`); the reduction over t reads it
// after integrate(t), which is what preIntegrate(t+1) sees.
// TAGS: `[SimulatableBrawler]` is in the `[@og]` whitelist; `[HitDetection]` is not.
// ============================================================================

#include "catch_amalgamated.hpp"

#include "OGBrawler/Attacks/Projectile/ProjectileHitDetectionSystem.h"
#include "OGBrawler/Attack/BrawlerHitRoutingSystem.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "../../BrawlerTestInputs.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGSimulation/SimulationObjectStorage.h"
#include "OGSimulation/SimulationIntegrationExecutor.h"
#include "OGSimulation/SimulatableList.h"
#include "OGSimulation/SystemsExecutor.h"
#include "OGSimulation/SimulationTimeContext.h"
#include "OGSimulation/PhysicsBodyAdapter.h"
#include "OGSimulation/SpatialQueryAdapter.h"
#include "OGSimulation/PhysicsBodyState.h"
#include "OGSimulation/SpatialQueryResult.h"
#include "OGSimulation/SimulationFrame.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace hitDetectionBehaviourTests
{
namespace
{

constexpr float kDt = 1.f / 60.f;

constexpr std::uint32_t kAttackerRoot     = 30u;
constexpr std::uint32_t kTargetRoot       = 31u;
constexpr std::uint32_t kTargetGuardBody  = 32u;
constexpr std::uint32_t kTargetGuardShape = 33u;
// [og-netcode-v2-field-defects task 17] The attacker's projectile slot 0, for the projectile cases.
constexpr std::uint32_t kProjectileVolume = 60u;
constexpr std::uint32_t kProjectileBody   = 70u;
constexpr float         kTargetDistance   = 1.5f;
constexpr int           kContactSwingTick = 24;

// Same geometry as the order-swap rig: 0.5 rad off the attacker line, seq 0/2 side = blocks.
inline glm::vec3 blockingAim()   { return glm::vec3(-std::sin(0.5f), 0.f, std::cos(0.5f)); }
// A guard facing away from the attacker: never blocks (the order-swap rig's name).
inline glm::vec3 turnedAwayAim() { return glm::vec3(0.f, 0.f, -1.f); }
// A shot the blocking guard faces head-on: the projectile's block test reads -spawnDir.
inline glm::vec3 shotIntoTheGuard() { return -blockingAim(); }

struct Physics
{
    glm::mat4 guardTransform{ 1.f };
    glm::mat4 getBodyTransform(BodyId id) const
    { return id == BodyId{ kTargetGuardBody } ? guardTransform : glm::mat4(1.f); }
    void setBodyTransform(BodyId id, const glm::mat4& m)
    { if (id == BodyId{ kTargetGuardBody }) guardTransform = m; }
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
    bool guardShapeEnabled        = false;
    // [task 17] The attacker's projectile slot 0 touches the target: its guard (if enabled)
    // FIRST, then its body, the order a guard in front of the body presents.
    bool projectileOverlapsTarget = false;

    SpatialQueryReport overlap(const std::vector<QueryVolumeId>& volumeIds) const
    {
        SpatialQueryReport report;
        const bool projectile = std::find(volumeIds.begin(), volumeIds.end(),
                                          QueryVolumeId{ kProjectileVolume }) != volumeIds.end();
        if (projectile && projectileOverlapsTarget)
        {
            SpatialQueryHit body{};
            body.objectPosition   = glm::vec3(0.f, 0.f, -kTargetDistance);
            body.bodyId           = BodyId{ kTargetRoot };
            body.rootBodyId       = BodyId{ kTargetRoot };
            body.objectCategories = CollisionCategories::single(collisionCategory::body);
            if (guardShapeEnabled)
            {
                SpatialQueryHit guard = body;
                guard.bodyId           = BodyId{ kTargetGuardBody };
                guard.objectCategories = CollisionCategories::single(collisionCategory::guard);
                report.hits.push_back(guard);
            }
            report.hits.push_back(body);
            return report;
        }
        return report;
    }
    SweepHit sweep(QueryVolumeId, const glm::mat4&, const glm::vec3&) const { return SweepHit{}; }
    void setVolumeParentTransform(QueryVolumeId, const glm::mat4&) {}
    void enableShape(ShapeId id)  { if (id == ShapeId{ kTargetGuardShape }) guardShapeEnabled = true; }
    void disableShape(ShapeId id) { if (id == ShapeId{ kTargetGuardShape }) guardShapeEnabled = false; }
};
static_assert(SpatialQueryAdapter<Query>);

using ProjectileDetection = brawlerProjectile::HitDetectionSystem<Physics, Query>;

struct Rig
{
    using Exec = SimulationSystemsExecutor<SimulatableList<SimulatableBrawler>,
        simulatableBrawler::StaticData, ProjectileDetection, brawlerHitRouting::System>;
    // The production integration executor: integrateAll SKIPS an id with no resolved input,
    // which is what the resim NoSlot branch produces (collectResimInputAll emits nothing).
    using Integration = SimulationIntegrationExecutor<simulatableBrawler::StaticData, Physics, Query,
        SimulatableBrawler>;

    simulatableBrawler::StaticData staticData;
    SimulationObjectStorage<SimulatableBrawler> storage;
    Physics phys;
    Query   query;
    Exec        exec{ systemsFromServices, phys, query };
    Integration integration{ storage, staticData, phys, query };

    Rig()
    {
        staticData.m_movementStaticData.drivesBody = false;
        storage.add<SimulatableBrawler>(0u, SimulatableBrawler(staticData));
        storage.add<SimulatableBrawler>(1u, SimulatableBrawler(staticData));
        brawler(0u).setCharacterBindings({ BodyId{ kAttackerRoot } });
        brawler(1u).setCharacterBindings({ BodyId{ kTargetRoot } });
        auto& guard = brawler(1u).editPhysicsComposite()
            .edit<dAttackGuardSimulation::PhysicsDeclaration>().bindings;
        guard.ownBodyId    = BodyId{ kTargetGuardBody };
        guard.parentBodyId = BodyId{ kTargetRoot };
        guard.shapeIds     = { ShapeId{ kTargetGuardShape } };
        auto& shot = brawler(0u).editPhysicsComposite()
            .edit<brawlerProjectileSimulation::PhysicsDeclaration<0>>().bindings;
        shot.ownBodyId      = BodyId{ kProjectileBody };
        shot.parentBodyId   = BodyId{ kAttackerRoot };
        shot.queryVolumeIds = { QueryVolumeId{ kProjectileVolume } };
        exec.notifyCharacterRegistered(0u, storage, staticData, true);
        exec.notifyCharacterRegistered(1u, storage, staticData, true);
        reduce(0u, false);   // tick 0's own preIntegrate
    }

    SimulatableBrawler& brawler(unsigned int id) { return storage.get<SimulatableBrawler>(id); }

    static simulatableBrawler::PlayerInput makeInput(const glm::vec3& aim, bool attackLeft,
                                                     const glm::vec2& stick, std::uint8_t flags)
    {
        const glm::vec3 moveWorld = simFrame::fromForwardRight(stick, 0.f);
        return brawlerTestInputs::make({ .aimDirection       = aim,
                                         .attackLeft         = attackLeft,
                                         .moveStick          = stick,
                                         .moveDirectionWorld = moveWorld,
                                         .flags              = flags });
    }

    // The attacker presses seq 0 at pressTick (pressTick < 0: never).
    static simulatableBrawler::PlayerInput attackerInput(int t, int pressTick)
    {
        const bool press = t == pressTick;
        return makeInput(glm::vec3(0.f, 0.f, -1.f), press,
                         press ? glm::vec2(0.f, -1.f) : glm::vec2(0.f), 0u);
    }
    // The target idles holding a guard: blocking (default) or turned away from the attacker.
    static simulatableBrawler::PlayerInput targetInput(bool guardFacesAttacker = true)
    {
        return guardFacesAttacker
            ? makeInput(blockingAim(), false, glm::vec2(0.f), brawlerMovementSimulation::kInputFlagHoldGuard)
            : makeInput(turnedAwayAim(), false, glm::vec2(0.f), 0u);
    }

    // The reduction's hook for tick `t`: the systems executor's preIntegrate for step t.
    // `kind` is the prediction clock's step kind (a graduated Skip: `t` is two past the last
    // integrated tick).
    void reduce(std::uint32_t t, bool resim, StepKind kind = StepKind::Normal)
    {
        const SimulationTimeStep s(t, resim, kind, kDt);
        exec.firePreIntegrate(s, storage, staticData, /*isAuthority*/ !resim);
    }

    // One tick in production order, cut after the next step's preIntegrate (see the banner).
    void step(std::uint32_t t, bool resim, const ResolvedInputs<SimulatableBrawler>& inputs,
              const std::function<void()>& afterIntegrate = {})
    {
        const SimulationTimeStep s(t, resim, false, false, kDt);
        integration.integrateAll(s, inputs);
        if (afterIntegrate)
            afterIntegrate();
        exec.firePostIntegrate(s, storage, staticData, /*isAuthority*/ !resim);
        reduce(t + 1u, resim);
    }

    ResolvedInputs<SimulatableBrawler> inputsFor(int t, int pressTick, bool guardFacesAttacker = true)
    {
        ResolvedInputs<SimulatableBrawler> inputs;
        auto& map = std::get<0>(inputs);
        map.emplace(0u, attackerInput(t, pressTick));
        map.emplace(1u, targetInput(guardFacesAttacker));
        return inputs;
    }

    // [task 17] Put the attacker's projectile slot 0 in flight, as the pool's spawn writes it.
    void launchShot(std::uint32_t spawnTick, const glm::vec3& spawnDir)
    {
        auto& slot = brawler(0u).editAllState().editState()
            .edit<brawlerProjectileSimulation::State>().slots[0];
        slot.spawnTick = spawnTick;
        slot.spawnPos  = glm::vec3(0.f, 0.5f, 4.f);
        slot.spawnDir  = spawnDir;
        slot.endTick   = 0u;
        slot.endReason = 0u;
    }

    DAttackState machine(unsigned int id)
    {
        return brawler(id).getAllState().getState()
            .get<dAttackMachineSimulation::State>().m_currentState;
    }
    DAttackState attackerMachine() { return machine(0u); }

    const brawlerHitRouting::derivedState::InboundHit& inbound(unsigned int id)
    {
        return brawler(id).getAllState().getDerivedState().get<brawlerHitRouting::derivedState::InboundHit>();
    }

    // The wire State of both characters at the end of a tick: what prepareResimAll restores.
    struct Snapshot { simulatableBrawler::State a; simulatableBrawler::State b; };
    Snapshot snapshot()
    {
        return { brawler(0u).getAllState().getState(), brawler(1u).getAllState().getState() };
    }
    void restore(const Snapshot& s)
    {
        brawler(0u).editAllState().editState() = s.a;
        brawler(1u).editAllState().editState() = s.b;
    }
};

inline const char* name(DAttackState s) { return dAttackMachineSimulation::dAttackStateName(s); }

} // namespace
} // namespace hitDetectionBehaviourTests

using namespace hitDetectionBehaviourTests;

// ---------------------------------------------------------------------------
// 1c. Replay anchored at the END of tick T, the last tick the attacker's projectile is in flight on
// the wire, when it is BLOCKED by the guard on T+1. Live, the shooter recoils (GuardFlinch, from any
// state: machine G-04) on T+1.
// ⚠ [og-attackstatetransition-cleanup task 4] NO LONGER: machine G-04 is retired and routing branch
// 4 with it (user ruling 2026-10-03), so live and replay both leave the shooter Idle. The case was
// `HitDetection.Behaviour.ReplayAnchoredAtTheEndOfTheProjectileBlockTickRecoils`; renamed, and it now
// asserts what the replay must still reproduce: the block itself, the slot ended with endReason 4 on
// T+1, and the same shooter state as live.
// PRE-TASK-20 (RED): routing branch 4 matched `slot.endTick == currentTick` in post-integrate of the
// block tick; a replay starting after it never re-ran that pass, and the slice held the frontier's
// `false`.
// [og-netcode-v2-field-defects task 17] Re-homed onto the detector. Until task 17 this case wrote the
// ENDED slot by hand after integrate(T) (endTick T, endReason 4) and routing matched that endTick
// against the tick integrated last. The shot is now DETECTED: brawlerHitDetection's projectile
// pass checks it at its tick-(T+1) closed-form position in preIntegrate(T+1), routes the block in
// the same pass, and integrate(T+1) recoils the shooter and ends the slot. The replay restores the
// end of T, where the slot is still in flight, and re-detects. The assertions are unchanged except
// the slot premise, which now reads the slot in flight at the anchor and ended with 4 on T+1.
// ---------------------------------------------------------------------------
TEST_CASE("HitDetection.Behaviour.ReplayAnchoredAtTheEndOfTheProjectileBlockTickReDetectsTheBlock",
          "[SimulatableBrawler][HitDetection]")
{
    const int T = 40;
    const int frontier = T + 4;
    Rig rig;

    auto launch = [&rig, T]() { rig.launchShot(static_cast<std::uint32_t>(T - 3), shotIntoTheGuard()); };

    Rig::Snapshot endOfT;
    DAttackState liveAtT1 = DAttackState::Idle;
    unsigned int liveEndReasonAtT1 = 0u;
    for (int t = 0; t <= frontier; ++t)
    {
        // Contact from T+1 on: step(T)'s reduction IS preIntegrate(T+1).
        rig.query.projectileOverlapsTarget = t >= T;
        rig.step(static_cast<std::uint32_t>(t), false, rig.inputsFor(t, -1),
                 t == T - 3 ? std::function<void()>(launch) : std::function<void()>{});
        if (t == T)
            endOfT = rig.snapshot();
        if (t == T + 1)
        {
            liveAtT1 = rig.attackerMachine();
            liveEndReasonAtT1 = rig.brawler(0u).getAllState().getState()
                .get<brawlerProjectileSimulation::State>().slots[0].endReason;
        }
    }
    REQUIRE(liveAtT1 == DAttackState::Idle);   // no shooter recoil since og-attackstatetransition-cleanup task 4
    REQUIRE(endOfT.a.get<brawlerProjectileSimulation::State>().slots[0].endTick == 0u);   // in flight at T
    REQUIRE(liveEndReasonAtT1 == 4u);

    rig.restore(endOfT);
    rig.query.projectileOverlapsTarget = true;
    rig.reduce(static_cast<std::uint32_t>(T + 1), true);
    rig.step(static_cast<std::uint32_t>(T + 1), true, rig.inputsFor(T + 1, -1));
    const DAttackState replayAtT1 = rig.attackerMachine();
    const auto& replaySlot = rig.brawler(0u).getAllState().getState()
        .get<brawlerProjectileSimulation::State>().slots[0];

    INFO("live shooter T+1=" << name(liveAtT1) << " replay shooter T+1=" << name(replayAtT1)
         << "; replay slot endTick=" << replaySlot.endTick << " endReason=" << unsigned(replaySlot.endReason));
    CHECK(replaySlot.endReason == 4u);
    CHECK(replaySlot.endTick == static_cast<std::uint32_t>(T + 1));
    CHECK(replayAtT1 == DAttackState::Idle);
    CHECK(replayAtT1 == liveAtT1);
}

// ---------------------------------------------------------------------------
// 1d. A projectile that reaches the target across a client graduated SKIP step (task 20 review F1).
// ClientPredictionClock's Skip advances the frontier by two: the step tick is L+2, and L+1 is only
// backfilled (SimulationReconciliation backfillSkippedTick), never integrated. The shot must be
// routed exactly once, and the next Normal step (L+3) must not route it again.
// Task 20 as first shipped matched `endTick == step.getTick() - 1` and dropped both signals below
// (RED, impl_notes_defect_20.md "Rework (1)"); Rework (1) fixed it with a per-step-kind offset.
// [og-netcode-v2-field-defects task 17] Re-homed onto the detector, which removed that offset. The
// shot is in flight at L and in contact from the Skip step on: preIntegrate(L+2) checks it at its
// tick-(L+2) closed-form position (the position integrate(L+2) snaps it to; integrate never visits
// L+1 either), routes the outcome in the same pass, and integrate(L+2) reacts and ends the slot.
// No tick arithmetic anywhere. The assertions are unchanged.
// ---------------------------------------------------------------------------
namespace hitDetectionBehaviourTests
{
struct SkipStepOutcome
{
    bool         hitRoutedOnSkip      = false;   // target's wasHitThisTick after pre(L+2)
    unsigned int shotEndReason        = 0u;      // the slot's endReason after integrate(L+2): 2 hit, 4 blocked
    std::uint32_t shotEndTick         = 0u;      // the slot's endTick after integrate(L+2)
    DAttackState shooterAfterSkip     = DAttackState::Idle;
    DAttackState targetAfterSkip      = DAttackState::Idle;
    bool         reRoutedOnNextNormal = false;   // the hit set again by pre(L+3)
};

// `blocked`: the target holds its guard facing the shot (a block); otherwise it turns its guard away
// and the shot hits its body (branch 3). [og-attackstatetransition-cleanup task 4] A block routes
// nothing any more (branch 4 and wasProjectileBlockedThisTick are gone), so the block row reads the
// slot the projectile integrate ended instead of the shooter's slice.
inline SkipStepOutcome runProjectileContactOnASkipStep(bool blocked)
{
    constexpr std::uint32_t L = 40u;
    Rig rig;
    const glm::vec3 shotDir = blocked ? shotIntoTheGuard() : glm::vec3(0.f, 0.f, -1.f);
    auto launch = [&rig, shotDir]() { rig.launchShot(L - 3u, shotDir); };
    for (std::uint32_t t = 0u; t < L; ++t)          // ends with the Normal pre(L)
        rig.step(t, false, rig.inputsFor(static_cast<int>(t), -1, blocked),
                 t == L - 3u ? std::function<void()>(launch) : std::function<void()>{});

    const SimulationTimeStep sL(L, false, StepKind::Normal, kDt);
    rig.integration.integrateAll(sL, rig.inputsFor(static_cast<int>(L), -1, blocked));
    rig.exec.firePostIntegrate(sL, rig.storage, rig.staticData, /*isAuthority*/ false);
    REQUIRE(rig.brawler(0u).getAllState().getState()
        .get<brawlerProjectileSimulation::State>().slots[0].endTick == 0u);   // in flight at L

    SkipStepOutcome out;
    rig.query.projectileOverlapsTarget = true;
    rig.reduce(L + 2u, false, StepKind::Skip);      // the Skip step's preIntegrate
    out.hitRoutedOnSkip   = rig.inbound(1u).wasHitThisTick;
    const SimulationTimeStep sSkip(L + 2u, false, StepKind::Skip, kDt);
    rig.integration.integrateAll(sSkip, rig.inputsFor(static_cast<int>(L + 2u), -1, blocked));
    out.shooterAfterSkip = rig.attackerMachine();
    out.targetAfterSkip  = rig.machine(1u);
    const auto& slot = rig.brawler(0u).getAllState().getState()
        .get<brawlerProjectileSimulation::State>().slots[0];
    out.shotEndReason = slot.endReason;
    out.shotEndTick   = slot.endTick;
    rig.exec.firePostIntegrate(sSkip, rig.storage, rig.staticData, /*isAuthority*/ false);

    rig.reduce(L + 3u, false);                      // the next Normal step
    out.reRoutedOnNextNormal = rig.inbound(1u).wasHitThisTick;
    return out;
}
} // namespace hitDetectionBehaviourTests

TEST_CASE("HitDetection.Behaviour.ProjectileHitOnTheTickBeforeASkipStepFlinchesTheTarget",
          "[SimulatableBrawler][HitDetection]")
{
    const SkipStepOutcome o = runProjectileContactOnASkipStep(false);   // branch 3
    INFO("slice after pre(L+2 skip): target wasHit=" << o.hitRoutedOnSkip
         << "; target after integrate(L+2)=" << name(o.targetAfterSkip)
         << "; re-routed on pre(L+3)=" << o.reRoutedOnNextNormal);
    CHECK(o.hitRoutedOnSkip);
    CHECK(o.targetAfterSkip == DAttackState::HitFlinch);
    CHECK(o.shotEndReason == 2u);
    CHECK_FALSE(o.reRoutedOnNextNormal);
}

// [og-attackstatetransition-cleanup task 4] Was `HitDetection.Behaviour.ProjectileBlockOnTheTickBeforeASkipStepRecoils`.
// The shooter no longer recoils; the block is still detected exactly once, on the Skip step.
TEST_CASE("HitDetection.Behaviour.ProjectileBlockOnTheTickBeforeASkipStepEndsTheShot",
          "[SimulatableBrawler][HitDetection]")
{
    const SkipStepOutcome o = runProjectileContactOnASkipStep(true);    // a block
    INFO("slot after integrate(L+2 skip): endReason=" << o.shotEndReason << " endTick=" << o.shotEndTick
         << "; shooter after integrate(L+2)=" << name(o.shooterAfterSkip)
         << "; re-routed on pre(L+3)=" << o.reRoutedOnNextNormal);
    CHECK(o.shotEndReason == 4u);
    CHECK(o.shotEndTick == 42u);
    CHECK(o.shooterAfterSkip == DAttackState::Idle);
    CHECK_FALSE(o.hitRoutedOnSkip);
    CHECK_FALSE(o.reRoutedOnNextNormal);
}


#endif // WITH_LOW_LEVEL_TESTS
