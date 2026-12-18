// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

// ============================================================================
// THE HIT-ROUTING SYSTEM IS THE SINGLE RESOLVER  [movement-sim task 27]
//
// SUBJECT: `brawlerHitRouting::System::preIntegrate` (postIntegrate until og-netcode-v2-field-
// defects task 20 moved the pass into the consuming tick) -- specifically the part task 27 added. The
// routing pass already turned a radial overlap or a projectile impact into
// `wasHitThisTick` on the struck character's off-wire slice; it now turns it into the WHOLE
// reaction: kind, speed, direction and the lockout dwell.
//
// ⭐⭐ WHY HERE AND NOWHERE ELSE, and it is an ownership argument rather than a convenience.
// The dwell for a knockback is `max(lockoutDuration, knockbackSpeed / launchDecel)`. The machine
// cannot compute it -- `launchDecel` lives in `brawlerMovementSimulation::StaticData`, which the
// machine's `IntegrationUtils` does not receive, and task 16 turns such literals into ONE-TIME
// cvar reads, so a typed constant beside `kHitFlinchDuration` would be right on the day it shipped
// and silently wrong the day a cvar moved. The movement sim cannot compute it either: it never
// sees the attack table. The routing system is the ONE actor that already holds both, because
// the routing pass (`preIntegrate` since og-netcode-v2-field-defects task 20) receives the
// composite `simulatableBrawler::StaticData`. Resolving it here means
// NEITHER sub-simulation learns the other's constants.
//
// ⛔ THESE CASES DRIVE THE SYSTEM, NOT A COPY OF ITS ARITHMETIC. `resolveHitReaction` is a
// private static; every expectation below is built from the SHIPPED `HitReactionSpec` rows and the
// SHIPPED `launchDecel`, read off the same `simulatableBrawler::StaticData` the system is handed,
// so a retune moves both sides together and a case never asserts its own copy of a constant.
//
// TAGS: `[SimulatableBrawler]` is deliberate and it is NOT decoration -- it is the tag `[@og]`
// already whitelists (`OgTagAliases.cpp`), so these cases move the suite count because they are
// new cases and not because the filter was widened to admit them.
// ============================================================================

#include <memory>
#include <vector>

#include "catch_amalgamated.hpp"

#include "OGBrawler/Attacks/Radial/RadialHitDetectionSystem.h"
#include "OGBrawler/Attacks/Projectile/ProjectileHitDetectionSystem.h"
#include "OGBrawler/Attack/BrawlerHitRoutingSystem.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "../../BrawlerTestInputs.h"
#include "OGBrawler/Attack/HitReaction.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
#include "OGBrawler/Attacks/Radial/DAttackDirectionClassifier.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSequence.h"
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGSimulation/SimulationObjectStorage.h"
#include "OGSimulation/StorageView.h"
#include "OGSimulation/SimulationTimeContext.h"
#include "OGSimulation/PhysicsBodyAdapter.h"
#include "OGSimulation/SpatialQueryAdapter.h"
#include "OGSimulation/PhysicsBodyState.h"
#include "OGSimulation/QueryGeometry.h"
#include "OGSimulation/SpatialQueryResult.h"
#include "OGSimulation/SimulationFrame.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

#include "glm/geometric.hpp"

namespace hitRoutingTests
{
namespace
{

constexpr float kDt = 1.f / 60.f;

// Two registered characters, the routing system, and the two handles a case needs to pose a hit:
// the attacker's radial DerivedState (where `hitsThisTick[]` lives) and the target's inbound slice.
//
// ⚠ THE STORAGE IS THE PRODUCTION ONE. `brawlerHitRouting::System` takes a view of it, built by
// `makeSystemView` as the executor builds it [og-brawler-feature-separation P4a], and walks it by ascending id (D4), so a rig that
// handed it a hand-built vector would be testing a different walk order from the one that ships.
struct FRoutingRig
{
    simulatableBrawler::StaticData staticData;
    SimulationObjectStorage<SimulatableBrawler> storage;
    brawlerHitRouting::System system;

    FRoutingRig()
    {
        storage.add<SimulatableBrawler>(0u, SimulatableBrawler(staticData));
        storage.add<SimulatableBrawler>(1u, SimulatableBrawler(staticData));
        brawler(0u).setCharacterBindings({ BodyId{ 10u } });
        brawler(1u).setCharacterBindings({ BodyId{ 11u } });
        system.onCharacterRegistered(0u, makeSystemView<brawlerHitRouting::System::OnCharacterRegistered>(storage), staticData);
        system.onCharacterRegistered(1u, makeSystemView<brawlerHitRouting::System::OnCharacterRegistered>(storage), staticData);
    }

    SimulatableBrawler& brawler(unsigned int id) { return storage.get<SimulatableBrawler>(id); }

    BodyId rootBodyId(unsigned int id) { return brawler(id).getCharacterBindings().capsuleBodyId; }

    void setPosition(unsigned int id, glm::vec3 p)
    {
        brawler(id).editAllState().editState()
            .edit<brawlerMovementSimulation::State>().bodyState.position = p;
    }

    // The attacker's wire sequence id -- the thing the resolver indexes the reaction table with.
    void setSequence(unsigned int id, unsigned int sequenceId)
    {
        brawler(id).editAllState().editState()
            .edit<dAttackRadialSimulation::State>().currenSequenceId = sequenceId;
    }

    // The attacker's wire aim, as `setRadialSimulationInitialConditions` writes it: an angle from
    // +X about an axis that is +Z or -Z. This is the ONLY aim on the wire, and it is the resolver's
    // fallback when the two body positions coincide exactly.
    void setAim(unsigned int id, float angleRadians, float axisZ)
    {
        auto& ic = brawler(id).editAllState().editState()
            .edit<dAttackRadialSimulation::InitialConditions>();
        ic.initialAimAngle = angleRadians;
        ic.initialAimRotationAxis = glm::vec3(-0.f, -axisZ, 0.f);
    }

    // Raise a radial DAMAGING hit from `attackerId` onto `targetId`, the way
    // `brawlerHitDetection::detectRadialHits` does (the radial's `collisionCheck` until
    // og-netcode-v2-field-defects task 9 moved detection into a system).
    //
    // ⭐ [movement-sim task 83] The default tangent is the ZERO VECTOR.
    // [og-netcode-v2-field-defects task 27] The detector registers a hit in `hitsThisTick`
    // only, with the struck character's peer-stable id; the attacker's own integrate records
    // that id in the synced `State::hitTargets` ledger on the next integrate. Routing reads
    // neither the ledger nor the id, so this rig poses the signal alone (until task 27 it also
    // pushed the same hit into the derived per-SWING ledger, which no longer exists).
    // The zero tangent is not laziness either: it is the DEGENERATE case, and it is what
    // keeps the two pre-task-83 direction cases below meaningful. They assert the
    // away-from-attacker rule, which is now the FALLBACK rather than the primary rule, and
    // a zero tangent is exactly the input that selects it.
    void raiseRadialHit(unsigned int attackerId, unsigned int targetId,
                        glm::vec3 swingTangent = glm::vec3(0.f))
    {
        dAttackRadialSimulation::DAttackHit hit{};
        hit.position = glm::vec3(0.f);
        hit.hitRootBodyId = rootBodyId(targetId);
        hit.swingTangent = swingTangent;
        hit.targetId = static_cast<SimCharacterId>(targetId);
        auto& derived = brawler(attackerId).editAllState().editDerivedState()
            .edit<dAttackRadialSimulation::DerivedState>();
        derived.editHitsThisTick().push_back(hit);
    }

    void clearRadialHits(unsigned int attackerId)
    {
        auto& derived = brawler(attackerId).editAllState().editDerivedState()
            .edit<dAttackRadialSimulation::DerivedState>();
        derived.editHitsThisTick().clear();
    }

    // Pose a projectile HIT the way brawlerHitDetection's projectile pass reports one: the slot is
    // in flight on the wire, and the pass's per-slot outcome (detectedThisTick) names the struck
    // character. [og-netcode-v2-field-defects task 17] Until task 17 this ended the wire slot
    // (endTick = a tick, endReason 2, hitRootBodyId) and routing matched that endTick against the
    // tick integrated last; routing now reads the outcome, and the pass is what resets it.
    void raiseProjectileHit(unsigned int attackerId, unsigned int targetId, glm::vec3 spawnDir)
    {
        auto& slot = brawler(attackerId).editAllState().editState()
            .edit<brawlerProjectileSimulation::State>().slots[0];
        slot.spawnTick = 1u;
        slot.spawnDir  = spawnDir;
        auto& detected = brawler(attackerId).editAllState().editDerivedState()
            .edit<brawlerProjectileSimulation::DerivedState>().detectedThisTick[0];
        detected.outcome          = brawlerProjectileSimulation::SlotOutcome::Hit;
        detected.struckRootBodyId = rootBodyId(targetId);
    }

    // [og-netcode-v2-field-defects task 20] The routing pass is preIntegrate of the step whose
    // integrate reads the slice. The tick is incidental to every branch since task 17.
    void route(std::uint32_t tick)
    {
        reportPosedHits();
        system.preIntegrate(SimulationTimeStep(tick, false, false, false, kDt),
                            makeSystemView<brawlerHitRouting::System::PreIntegrate>(storage), staticData);
    }

    // The same pass for an explicit step (a Skip, a Stall, a resim step).
    void routeStep(const SimulationTimeStep& step)
    {
        reportPosedHits();
        system.preIntegrate(step, makeSystemView<brawlerHitRouting::System::PreIntegrate>(storage), staticData);
    }

    // [og-brawler-feature-separation A12b] Routing applies only the hits the attacks REPORTED. In
    // production each attack's detection system reports them in its preIntegrate, after its
    // detection; this rig poses the detections by hand, so it reports them by hand before routing.
    // [og-brawler-feature-separation P5] It reports through the handles of a view built by `makeSystemView`
    // for the detection system's PreIntegrate, as the executor builds it.
    void reportPosedHits()
    {
        auto radial = makeSystemView<brawlerRadial::HitDetectionPreIntegrate>(storage).of<SimulatableBrawler>().sortedById();
        const brawlerAttack::HitTargets radialTargets(radial);
        for (auto& attacker : radial)
            brawlerRadial::reportHits(attacker, radialTargets, staticData,
                attacker.deps.externalDerived.edit<brawlerHitRouting::derivedState::ReportedHits>());
        auto projectile = makeSystemView<brawlerProjectile::HitDetectionPreIntegrate>(storage).of<SimulatableBrawler>().sortedById();
        const brawlerAttack::HitTargets projectileTargets(projectile);
        for (auto& attacker : projectile)
            brawlerProjectile::reportHits(attacker, projectileTargets, staticData,
                attacker.deps.externalDerived.edit<brawlerHitRouting::derivedState::ReportedHits>());
    }

    // Pose the shooter's projectile slot 1 BLOCKED by a guard, the way the detector's projectile
    // pass reports it (task 17; it used to end the wire slot with endReason 4).
    void raiseProjectileBlock(unsigned int shooterId)
    {
        auto& slot = brawler(shooterId).editAllState().editState()
            .edit<brawlerProjectileSimulation::State>().slots[1];
        slot.spawnTick = 1u;
        slot.spawnDir  = glm::vec3(0.f, 0.f, -1.f);
        brawler(shooterId).editAllState().editDerivedState()
            .edit<brawlerProjectileSimulation::DerivedState>().detectedThisTick[1].outcome =
                brawlerProjectileSimulation::SlotOutcome::BlockedByGuard;
    }

    // [movement-sim task 88] Pose a character's machine state as integrate would have left it at the
    // end of the previous tick -- what routing reads to choose a projectile's spec.
    void setMachineState(unsigned int id, DAttackState state, HitReactionKind reaction)
    {
        auto& machine = brawler(id).editAllState().editState()
            .edit<dAttackMachineSimulation::State>();
        machine.m_currentState = state;
        machine.m_hitReaction  = reaction;
    }

    const brawlerHitRouting::derivedState::InboundHit& inbound(unsigned int id)
    {
        return brawler(id).getAllState().getDerivedState()
            .get<brawlerHitRouting::derivedState::InboundHit>();
    }

    float launchDecel() const { return staticData.m_movementStaticData.launchDecel; }
};


// ===========================================================================
// [movement-sim task 83] THE END-TO-END HARNESS -- A REAL SWING, THE REAL ROUTING PASS, AND
// THE TARGET'S OWN MACHINE AND MOVEMENT SUB-SIMULATIONS.
//
// ⭐⭐ WHY IT HAD TO BE BUILT, and it is the lesson this task exists to record. The rig above
// POSES a hit: it writes one entry into the attacker's radial DerivedState and routes one
// tick. Task 27's LLTs did the same, and the defect the user found at PIE is a property of
// how long that entry LIVES -- which a rig that supplies it by hand cannot have an opinion
// about. The rig's FIDELITY, not the assertion, bounded what the suite could catch. So this
// harness supplies nothing: the real hit detection system registers the attacker's hit
// (task 9; it was the attacker's own collisionCheck), the
// attacker's own integrate decides when the swing ends, and the routing pass is asked the
// same question on every one of those ticks.
//
// ⚠ AND HERE IS WHAT *THIS* RIG CANNOT SEE, said out loud for the same reason:
//   * ONE ATTACKER AND ONE TARGET. Nothing here exercises the <= 4 distinct targets cap, the
//     deterministic attacker walk order (D4), or two attackers hitting one target on the
//     same tick.
//   * NO ROLLBACK. Every tick is a fresh forward tick. The replay-dedup hazard (design
//     section 4) -- the per-swing ledger was derived, was not restored on a resim, and a replay
//     anchored before the hit tick registered nothing -- is INVISIBLE here. It was closed by
//     og-netcode-v2-field-defects task 27 (the ledger is synced) and is pinned in
//     RadialHitDetectionBehaviourTest.cpp and BrawlerHitDedupPinsTest.cpp, not here.
//   * THE WEAPON NEVER ROTATES. The physics mock returns the identity for every body, so the
//     swing's segment never advances. That is what makes the hit tick a fixture choice
//     instead of a geometry, and it means this harness cannot say anything about a hit that
//     lands as the swing passes from one segment to the next.
//   * THE ATTACKER'S POSITION IS FROZEN and the target's overlap position is scripted, so a
//     direction re-resolved from MOVING positions -- the third side effect of the defect --
//     shows up here only as the hit count, never as a curve.
// ===========================================================================

namespace endToEnd
{

constexpr std::uint32_t kAttackerRoot    = 20u;
constexpr std::uint32_t kTargetRoot      = 21u;
constexpr std::uint32_t kRadialVolume    = 7u;
constexpr std::uint32_t kMovementVolume  = 91u;

// [movement-sim task 87] THE PROJECTILE POOL'S ids, one body and one query volume per slot.
// Distinct from every id above for the same reason the two gates in the adapter exist: ten
// sub-simulation instances reach the adapter per tick and a shared id would hand one sim's
// report to another. ⚠ INERT unless a case fires a Hadouken -- the projectile sim touches the
// adapter only for slots that are ALIVE, and a slot is alive only after a spawn request.
constexpr std::uint32_t kProjectileBody   = 31u;   // slots 0..2 -> 31, 32, 33
constexpr std::uint32_t kProjectileVolume = 61u;   // slots 0..2 -> 61, 62, 63
constexpr std::uint32_t kProjectileSlots  =
    static_cast<std::uint32_t>(brawlerProjectileSimulation::kMaxProjectilePoolSize);

// The capsule half height the production movement StaticData is authored against. Seating the
// target at halfHeight + rideHeight is the steady state: the vertical channel is then
// identically zero and the whole of the target's velocity is the knockback.
constexpr float kCapsuleHalfHeight = 0.96f;

// The attacker's weapon sits at the origin for the whole run (see the mock), so a target 150 cm
// out along +X is inside the production annulus (inner 90, outer 300) and exactly on the swing
// plane. 0.30 s into the swing is 18 ticks; the design's arithmetic is quoted against it.
constexpr float        kTargetDistance = 1.5f;
constexpr std::uint32_t kHitTick       = 18u;

// ⛔⛔ [movement-sim task 86] WHY THE RIG SCHEDULES THE OVERLAP AT ALL, and it is a real
// limitation of this fixture rather than a convenience.
//
// The radial's own damaging gate reads the WEAPON'S DIRECTION off the body transform
// (`detectRadialHits` -> `getAttackSegment(currentDirection)`), NOT `attackTimer`. This rig's
// `SwingPhysicsAdapter::getBodyTransform` returns the IDENTITY on every tick, so the weapon
// never rotates and that gate is constant for a whole swing -- it cannot express a wind-up.
// `weaponOverlapsTarget` is the stand-in: it opens the query `windUpTicks` after a swing
// STARTS, which is where the weapon would have reached the target.
//
// ⚠ `kHitTick` IS THAT WIND-UP, and it is the rig's ONE authored number about the swing:
// sequences 0, 1 and 4 all open their Damaging keyframe at 0.30 s, which is 18 ticks at
// 60 Hz. ⛔ It is the offset from a swing's START, not an absolute tick -- a case that starts
// a SECOND swing gets the same 18 ticks of wind-up measured from that swing's own first tick.
// ⛔ Do NOT read it as a measured quantity: the fixture cannot measure it, which is exactly
// why it is spelled once, here, next to the reason.

struct SwingPhysicsAdapter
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
};

static_assert(PhysicsBodyAdapter<SwingPhysicsAdapter>);

// ⛔ TWO GATES, NOT ONE. Ten sub-simulation instances reach this adapter per tick (five each on
// two characters). The overlap report must reach the ATTACKER's radial volume and nothing else
// -- the target's guard volume would otherwise see the same report -- and the ground sweep must
// reach the TARGET's movement volume and nothing else.
struct SwingQueryAdapter
{
    SpatialQueryReport radialReport;
    bool               weaponOverlapsTarget = false;
    SweepHit           ground;

    // ⭐⭐ [movement-sim task 87] THE PROJECTILE'S OVERLAP IS A DISTANCE TEST, NOT A SCHEDULE,
    // and that is the one way this arm is BETTER instrumented than the melee one above.
    // `kHitTick` has to be authored because the weapon never rotates here; the projectile has
    // no such problem -- its closed-form position is published to the query layer on every
    // tick it is alive (`setVolumeParentTransform`, immediately before the overlap is asked;
    // by brawlerHitDetection's projectile pass since og-netcode-v2-field-defects task 17),
    // so the fixture can answer the overlap from the REAL separation and the hit tick comes out
    // MEASURED. `projectileContactRadius` is the rig's one authored number about it: the
    // projectile's own collider radius plus the target capsule's, i.e. the separation at which
    // the two shapes touch. Both are read off the shipped StaticData, never spelled here.
    SpatialQueryReport projectileReport;
    glm::vec2          targetXY{ 0.f };
    float              projectileContactRadius = 0.f;
    std::array<glm::vec3, kProjectileSlots> projectilePos{};

    SpatialQueryReport overlap(const std::vector<QueryVolumeId>& volumeIds) const
    {
        const bool attackerRadial =
            std::find(volumeIds.begin(), volumeIds.end(), QueryVolumeId{ kRadialVolume })
                != volumeIds.end();
        if (attackerRadial)
            return weaponOverlapsTarget ? radialReport : SpatialQueryReport{};

        // [movement-sim task 87] THE THIRD GATE. One volume per pool slot, answered from that
        // slot's last published position -- so a slot that is not alive (and therefore never
        // published one) cannot be answered at all, and every case written before this task
        // sees the same empty report it always did.
        for (std::uint32_t slot = 0u; slot < kProjectileSlots; ++slot)
        {
            if (std::find(volumeIds.begin(), volumeIds.end(),
                          QueryVolumeId{ kProjectileVolume + slot }) == volumeIds.end())
                continue;
            const glm::vec3& p = projectilePos[slot];
            return (glm::length(simFrame::forwardRight(p) - targetXY) <= projectileContactRadius)
                 ? projectileReport : SpatialQueryReport{};
        }
        return SpatialQueryReport{};
    }

    SweepHit sweep(QueryVolumeId volumeId, const glm::mat4&, const glm::vec3&) const
    {
        return volumeId == QueryVolumeId{ kMovementVolume } ? ground : SweepHit{};
    }

    // [movement-sim task 87] WHERE THE PROJECTILE'S POSITION COMES FROM. The detector's
    // projectile pass (the projectile sim's integrate until og-netcode-v2-field-defects task 17)
    // derives pos(t) from the closed form and publishes it here for every alive slot right
    // before querying that slot's overlap, so recording it is enough to answer the overlap from
    // the real separation. Nothing else in this fixture writes `projectilePos`.
    void setVolumeParentTransform(QueryVolumeId volumeId, const glm::mat4& transform)
    {
        for (std::uint32_t slot = 0u; slot < kProjectileSlots; ++slot)
            if (volumeId == QueryVolumeId{ kProjectileVolume + slot })
                projectilePos[slot] = glm::vec3(transform[3]);
    }
    void enableShape(ShapeId)  {}
    void disableShape(ShapeId) {}
};

static_assert(SpatialQueryAdapter<SwingQueryAdapter>);

// One tick's observation, recorded AFTER the routing pass -- which is where a reader of the
// slice stands, because routing owns the reset/set lifecycle.
// [og-netcode-v2-field-defects task 20] The routing pass over tick t is preIntegrate of t+1, after
// the engine step. `run` below calls it at the END of its tick-t iteration, so sample t still
// stands between the reduction over t and integrate(t+1) -- the observation point every case in
// this file was written against. Nothing below moved index because of it.
struct TickSample
{
    std::uint32_t tick            = 0u;
    unsigned int  radialSequence  = InvalidAttackSequenceId;
    std::size_t   ledgerTargets   = 0;   // the per-SWING ledger: synced State::hitTargets in use
    std::size_t   hitsThisTick    = 0;   // the per-TICK signal
    bool          wasHitThisTick  = false;
    DAttackState  targetMachine   = DAttackState::Idle;
    // [movement-sim task 86] The ATTACKER's machine state, so a case can see the swing end,
    // the drop to Idle and the fresh swing as three separate observations rather than
    // inferring them from the radial sequence id alone.
    DAttackState  attackerMachine = DAttackState::Idle;
    glm::vec2     hitDirectionXY{ 0.f };
    glm::vec3     targetVelocity{ 0.f };
    glm::vec3     targetPosition{ 0.f };
    // [movement-sim task 87] The attacker's projectile slot 0, so the shot is observable as it
    // travels and ends rather than only through the hit it routes. Identically zero on every
    // case that fires none.
    glm::vec3     projectilePos{ 0.f };
    std::uint32_t projectileSpawnTick = 0u;
    std::uint32_t projectileEndTick   = 0u;
    unsigned int  projectileEndReason = 0u;
    // [movement-sim task 88] The routed reaction on the target's slice, so a case can tell a
    // projectile Stun from a projectile Knockback at the pass that routed it.
    HitReactionKind reactionKind   = HitReactionKind::Stun;
    float           knockbackSpeed = 0.f;
};

struct FEndToEndRig
{
    simulatableBrawler::StaticData staticData;
    SimulationObjectStorage<SimulatableBrawler> storage;
    brawlerHitRouting::System system;
    SwingPhysicsAdapter phys;
    SwingQueryAdapter   query;
    // [og-netcode-v2-field-defects task 9] The detectors, the radial's then the projectile's, fired before
    // routing exactly as the composition's systems executor fires them (all in preIntegrate since task 20).
    // Declared AFTER the adapters they point at.
    brawlerRadial::HitDetectionSystem<SwingPhysicsAdapter, SwingQueryAdapter> detection{ phys, query };
    brawlerProjectile::HitDetectionSystem<SwingPhysicsAdapter, SwingQueryAdapter> projectileDetection{ phys, query };

    glm::vec2 attackerStick{ 0.f, -1.f };   // (0,-1) against aim (1,0,0) -> the right swing

    // [movement-sim task 86] THE FOLLOW-UP PRESS. -1 == off, which is every case written
    // before this task, so none of them changes the input it drives.
    int       followUpHoldFromTick = -1;

    // [movement-sim task 87] THE HADOUKEN. -1 == off; a tick number makes the attacker's
    // machine see `triggeredActionId == kHadoukenActionId` on exactly that tick, which is what
    // the shipped input layer's motion matcher delivers when a motion completes. On that tick
    // the attack BUTTONS are left alone, so the projectile is the only thing that fires.
    // ⛔ IT CANNOT BE TICK 0. `ProjectileSlot::isAlive` reads `spawnTick != 0` as "this slot
    // never spawned", so a projectile spawned on tick 0 is born free and never queries an
    // overlap. That is a property of the shipped slot encoding, not of this fixture.
    int       hadoukenOnTick = -1;
    // [movement-sim task 88] Keep the tick-0 melee press EVEN WHEN a Hadouken is scheduled, so a
    // case can swing first and shoot later. Off by default: every earlier case that sets
    // `hadoukenOnTick` still presses nothing on tick 0.
    bool      meleeOnTickZeroWithHadouken = false;
    glm::vec2 followUpStick{ 0.f, -1.f };   // -> kRightSequenceId (0), a left/right swing
    std::vector<TickSample> samples;

    FEndToEndRig()
    {
        // ⛔ THE PASSENGER ARM, AND IT IS A RIG CHOICE WITH A REASON. `drivesBody` ships TRUE;
        // under it step 5 sets kFlagHasCommand, which un-gates step 6', which then reads a
        // push-out that exists only because this rig has no solver. `engineStep()` below IS
        // this rig's engine, and it integrates the command exactly, so the passenger arm is
        // the honest configuration. Nothing this task changes lives in step 5 or 6'.
        staticData.m_movementStaticData.drivesBody = false;

        storage.add<SimulatableBrawler>(0u, SimulatableBrawler(staticData));
        storage.add<SimulatableBrawler>(1u, SimulatableBrawler(staticData));
        brawler(0u).setCharacterBindings({ BodyId{ kAttackerRoot } });
        brawler(1u).setCharacterBindings({ BodyId{ kTargetRoot } });

        brawler(0u).editPhysicsComposite()
            .edit<dAttackRadialSimulation::PhysicsDeclaration>()
            .bindings.queryVolumeIds = { QueryVolumeId{ kRadialVolume } };

        auto& targetMovement = brawler(1u).editPhysicsComposite()
            .edit<brawlerMovementSimulation::PhysicsDeclaration>().bindings;
        targetMovement.ownBodyId      = BodyId{ kTargetRoot };
        targetMovement.parentBodyId   = BodyId{ kTargetRoot };
        targetMovement.queryVolumeIds = { QueryVolumeId{ kMovementVolume } };

        system.onCharacterRegistered(0u, makeSystemView<brawlerHitRouting::System::OnCharacterRegistered>(storage), staticData);
        system.onCharacterRegistered(1u, makeSystemView<brawlerHitRouting::System::OnCharacterRegistered>(storage), staticData);
        // [og-netcode-v2-field-defects task 27] The detector resolves a hit's root body to the
        // struck character's SimCharacterId through its own registration map.
        detection.onCharacterRegistered(0u, makeSystemView<brawlerRadial::HitDetectionOnCharacterRegistered>(storage), staticData);
        detection.onCharacterRegistered(1u, makeSystemView<brawlerRadial::HitDetectionOnCharacterRegistered>(storage), staticData);

        // FLAT GROUND AT EXACTLY RIDE HEIGHT, scripted rather than swept: an infinite flat
        // floor gives a clearance that does not depend on where the capsule slid to, so a
        // constant hit is not a simplification here, it is the geometry.
        const float probeLength = staticData.m_movementStaticData.rideHeight
                                + staticData.m_movementStaticData.snapDistance;
        query.ground.blocked     = true;
        query.ground.fraction    = staticData.m_movementStaticData.rideHeight / probeLength;
        query.ground.normal      = glm::vec3(0.f, 1.f, -0.f);
        query.ground.impactPoint =
            simFrame::withHeight(glm::vec3(0.f), -staticData.m_movementStaticData.rideHeight);

        const float seatZ = kCapsuleHalfHeight + staticData.m_movementStaticData.rideHeight;
        setPosition(0u, simFrame::withHeight(glm::vec3(0.f), seatZ));
        setPosition(1u, glm::vec3(0.f, seatZ, -kTargetDistance));

        SpatialQueryHit hit{};
        hit.objectPosition   = glm::vec3(0.f, 0.f, -kTargetDistance);
        hit.bodyId           = BodyId{ kTargetRoot };
        hit.rootBodyId       = BodyId{ kTargetRoot };
        hit.objectCategories = CollisionCategories::single(collisionCategory::body);
        query.radialReport.hits.push_back(hit);

        // [movement-sim task 87] THE PROJECTILE POOL, bound for ALL THREE slots rather than
        // just the one a Hadouken lands in: the pool picks the lowest FREE slot itself, and a
        // fixture that bound only slot 0 would be quietly deciding that for it.
        // ⚠ Binding is INERT on its own -- these structs are only read for an alive slot.
        auto bindSlot = [](auto& declaration, std::uint32_t slot)
        {
            declaration.bindings.ownBodyId      = BodyId{ kProjectileBody + slot };
            declaration.bindings.parentBodyId   = BodyId{ kAttackerRoot };
            declaration.bindings.queryVolumeIds = { QueryVolumeId{ kProjectileVolume + slot } };
        };
        bindSlot(brawler(0u).editPhysicsComposite()
                     .edit<brawlerProjectileSimulation::PhysicsDeclaration<0>>(), 0u);
        bindSlot(brawler(0u).editPhysicsComposite()
                     .edit<brawlerProjectileSimulation::PhysicsDeclaration<1>>(), 1u);
        bindSlot(brawler(0u).editPhysicsComposite()
                     .edit<brawlerProjectileSimulation::PhysicsDeclaration<2>>(), 2u);

        // The separation at which the projectile's collider touches the target's capsule, both
        // read off the SHIPPED static data. This is the fixture's whole model of the projectile
        // overlap the engine would report, and it is the only authored number in the arm.
        query.projectileContactRadius = staticData.m_projectileStaticData.colliderRadius
                                      + staticData.m_movementStaticData.capsuleRadius;
        SpatialQueryHit projectileHit{};
        projectileHit.objectPosition   = glm::vec3(0.f, 0.f, -kTargetDistance);
        projectileHit.bodyId           = BodyId{ kTargetRoot };
        projectileHit.rootBodyId       = BodyId{ kTargetRoot };
        projectileHit.objectCategories = CollisionCategories::single(collisionCategory::body);
        query.projectileReport.hits.push_back(projectileHit);
    }

    // [movement-sim task 87] MOVE THE TARGET, keeping the three places that have to agree in
    // step: its body position, the radial report's hit position (which the radial's own annulus
    // test reads) and the projectile report's. ⛔ The annulus is EXCLUSIVE at the inner radius
    // (`hitDistance > getInnerRadius()`), so a target seated exactly on it cannot be hit by a
    // swing at all -- which is what bounds how point-blank a FOLLOW-UP-able range can be.
    void setTargetDistance(float distance)
    {
        const float seatZ = kCapsuleHalfHeight + staticData.m_movementStaticData.rideHeight;
        setPosition(1u, glm::vec3(0.f, seatZ, -distance));
        query.radialReport.hits[0].objectPosition     = glm::vec3(0.f, 0.f, -distance);
        query.projectileReport.hits[0].objectPosition = glm::vec3(0.f, 0.f, -distance);
    }

    SimulatableBrawler& brawler(unsigned int id) { return storage.get<SimulatableBrawler>(id); }

    void setPosition(unsigned int id, glm::vec3 p)
    {
        brawler(id).editAllState().editState()
            .edit<brawlerMovementSimulation::State>().bodyState.position = p;
    }

    float knockbackSpeed() const
    { return staticData.m_hitReactions[dAttackDirection::kRightSequenceId].reaction.knockbackSpeed; }

    float launchDecel() const { return staticData.m_movementStaticData.launchDecel; }

    // v^2 / (2a) -- ruling #13's closed form, 500 cm at the shipped pair -- plus the exact
    // discretisation term of an N+1 tick linear ramp, v0*dt/2. 516.667 cm.
    float closedFormTravel() const
    {
        return knockbackSpeed() * knockbackSpeed() / (2.f * launchDecel())
             + knockbackSpeed() * kDt * 0.5f;
    }

    void run(int tickCount)
    {
        const glm::vec3 aim = glm::vec3(0.f, 0.f, -1.f);
        // [movement-sim task 86] The swing the overlap schedule hangs off. -1 == no swing is
        // active, so the weapon reaches nothing. For every case that starts exactly one swing on
        // tick 0 this evaluates to `tick >= 18` on every tick -- what this rig did before.
        int          swingStartTick = -1;
        unsigned int lastSequence   = InvalidAttackSequenceId;

        // [task 20] The systems' pre-integrate phase, over the end state of the previous tick.
        auto reduce = [this](std::uint32_t reducingTick)
        {
            // [movement-sim task 87; og-netcode-v2-field-defects task 17] The projectile's
            // contact test needs the target's CURRENT position and the adapter cannot see
            // simulation state, so the rig hands it over here, right before the pass that asks
            // the projectile overlap (it was handed over before integrate, which asked it until
            // task 17).
            const glm::vec3 targetPos = brawler(1u).getAllState().getState()
                .get<brawlerMovementSimulation::State>().bodyState.position;
            query.targetXY = simFrame::forwardRight(targetPos);

            const SimulationTimeStep pre(reducingTick, false, false, false, kDt);
            detection.preIntegrate(pre, makeSystemView<brawlerRadial::HitDetectionPreIntegrate>(storage), staticData);
            projectileDetection.preIntegrate(pre, makeSystemView<brawlerProjectile::HitDetectionPreIntegrate>(storage), staticData);
            system.preIntegrate(pre, makeSystemView<brawlerHitRouting::System::PreIntegrate>(storage), staticData);
        };
        reduce(0u);   // tick 0's own pre-integrate phase

        for (int t = 0; t < tickCount; ++t)
        {
            const std::uint32_t tick = static_cast<std::uint32_t>(t);
            query.weaponOverlapsTarget =
                swingStartTick >= 0 && t >= swingStartTick + int(kHitTick);

            // The attack is pressed on tick 0 and RELEASED afterwards: held, it would queue
            // the chained sequence at 0.3 s and a second swing would confuse the measurement.
            //
            // ⭐ [movement-sim task 86] THE ONE EXCEPTION IS THE FOLLOW-UP PRESS, and it is
            // HELD rather than pulsed because held is what the shipped input path delivers.
            // `brawlerInputCollection::BrawlerInputSample::leftAttack` is a LATCHED LEVEL bool (set
            // from Enhanced Input's Triggered, cleared on Completed), `makeSimPlayerInput`
            // forwards it verbatim, and the machine's Idle entry is a LEVEL test --
            // `if (playerInput.attackLeft || playerInput.attackRight)`. A player who holds the
            // button through their own recovery therefore swings on the FIRST Idle tick, and
            // this rig must not be kinder to them than the game is.
            const bool followUp = followUpHoldFromTick >= 0 && t >= followUpHoldFromTick;
            // ⭐ [movement-sim task 87] THE HADOUKEN TICK PRESSES NOTHING. The machine's Idle
            // case handles the matched motion AHEAD of the attack buttons and `break`s, so a
            // press on that tick would be discarded anyway -- but leaving it out is what makes
            // the projectile the only thing the arm fires, and it keeps `(t == 0)` meaning
            // "the melee press" for every case written before this one.
            const bool firing   = hadoukenOnTick >= 0 && t == hadoukenOnTick;
            const bool pressing = !firing
                && ((t == 0 && (hadoukenOnTick < 0 || meleeOnTickZeroWithHadouken)) || followUp);
            const glm::vec2 stick = (t == 0) ? attackerStick
                                  : (followUp ? followUpStick : glm::vec2(0.f));
            const glm::vec3 moveWorld = simFrame::fromForwardRight(stick, 0.f);

            const simulatableBrawler::PlayerInput attackerInput = brawlerTestInputs::make({
                .aimDirection       = aim,
                .attackLeft         = pressing,
                .moveStick          = stick,
                .moveDirectionWorld = pressing ? moveWorld : glm::vec3(0.f),
                // [movement-sim task 87] `triggeredActionId` is what the input layer's motion
                // matcher sets on the ONE tick a motion completes. Every case before this task
                // leaves `hadoukenOnTick` at -1 and therefore passes 0.
                .triggeredActionId  = firing ? inputSequence::kHadoukenActionId : 0u });

            const simulatableBrawler::PlayerInput targetInput =
                brawlerTestInputs::make({ .aimDirection = aim });

            const SimulationTimeStep step(tick, false, false, false, kDt);
            brawler(0u).integrate(step, attackerInput, phys, query, staticData);
            brawler(1u).integrate(step, targetInput, phys, query, staticData);

            // THE ENGINE STEP. Nothing inside integrate advances a body; the generic
            // captureBodyStatesAll pass does, and an engine-free rig has to stand in for it.
            // [task 20] It runs BEFORE the reduction over this tick, as physics step t runs
            // before preIntegrate(t+1) in production.
            glm::vec3 targetPositionAfterStep(0.f);
            {
                auto& ms = brawler(1u).editAllState().editState()
                    .edit<brawlerMovementSimulation::State>();
                ms.bodyState.position += ms.velocity * kDt;
                targetPositionAfterStep = ms.bodyState.position;
            }

            // The reduction over tick t: detection + routing in preIntegrate(t+1).
            reduce(tick + 1u);

            const auto& radialDerived = brawler(0u).getAllState().getDerivedState()
                .get<dAttackRadialSimulation::DerivedState>();
            const auto& targetState = brawler(1u).getAllState().getState();

            TickSample sample{};
            sample.tick           = tick;
            sample.radialSequence = brawler(0u).getAllState().getState()
                .get<dAttackRadialSimulation::State>().currenSequenceId;
            {
                const auto& ledger = brawler(0u).getAllState().getState()
                    .get<dAttackRadialSimulation::State>().hitTargets;
                sample.ledgerTargets = static_cast<std::size_t>(std::count_if(ledger.begin(), ledger.end(),
                    [](SimCharacterId id) { return id != SimCharacterId::None; }));
            }
            sample.hitsThisTick   = radialDerived.getHitsThisTick().size();
            sample.wasHitThisTick = brawler(1u).getAllState().getDerivedState()
                .get<brawlerHitRouting::derivedState::InboundHit>().wasHitThisTick;
            sample.hitDirectionXY = brawler(1u).getAllState().getDerivedState()
                .get<brawlerHitRouting::derivedState::InboundHit>().hitDirectionXY;
            sample.reactionKind   = brawler(1u).getAllState().getDerivedState()
                .get<brawlerHitRouting::derivedState::InboundHit>().reactionKind;
            sample.knockbackSpeed = brawler(1u).getAllState().getDerivedState()
                .get<brawlerHitRouting::derivedState::InboundHit>().knockbackSpeed;
            sample.targetMachine  = targetState.get<dAttackMachineSimulation::State>().m_currentState;
            sample.attackerMachine = brawler(0u).getAllState().getState()
                .get<dAttackMachineSimulation::State>().m_currentState;
            sample.targetVelocity = targetState.get<brawlerMovementSimulation::State>().velocity;
            // [movement-sim task 87] Slot 0 of the ATTACKER's pool -- the slot a single
            // Hadouken always lands in, the pool picking the lowest free one.
            {
                const auto& slot = brawler(0u).getAllState().getState()
                    .get<brawlerProjectileSimulation::State>().slots[0];
                sample.projectilePos        = slot.bodyState.position;
                sample.projectileSpawnTick  = slot.spawnTick;
                sample.projectileEndTick    = slot.endTick;
                sample.projectileEndReason  = slot.endReason;
            }

            sample.targetPosition = targetPositionAfterStep;

            // [movement-sim task 86] A FRESH SWING re-hangs the overlap schedule, and a swing
            // that ENDED closes it. The radial writes currenSequenceId in the same integrate the
            // machine started the swing in, so the open fires on the swing's FIRST tick --
            // including tick 0's, which is why the gate above starts closed.
            if (!isRealAttackSequence(sample.radialSequence))
                swingStartTick = -1;
            else if (sample.radialSequence != lastSequence)
                swingStartTick = t;
            lastSequence = sample.radialSequence;

            samples.push_back(sample);
        }
    }

    std::size_t hitTickCount() const
    {
        std::size_t n = 0;
        for (const TickSample& s : samples) if (s.wasHitThisTick) ++n;
        return n;
    }

    std::string trace(std::size_t from, std::size_t to) const
    {
        std::string text;
        for (std::size_t i = from; i < to && i < samples.size(); ++i)
        {
            const TickSample& s = samples[i];
            text += std::to_string(s.tick) + ":led" + std::to_string(s.ledgerTargets)
                  + "/tick" + std::to_string(s.hitsThisTick)
                  + "/hit" + (s.wasHitThisTick ? "1" : "0") + " ";
        }
        return text;
    }
};

} // namespace endToEnd

} // namespace
} // namespace hitRoutingTests

// ===========================================================================
// [movement-sim task 87] A POINT-BLANK PROJECTILE HIT, END TO END: routed once, a stun in place,
// for the authored dwell.
//
// ⚠ RETIRED HALF [og-attackstatetransition-cleanup task 4, user ruling 2026-10-04]. Until that
// task this case was HitRouting.ProjectilePointBlankFollowUpWindow, and its second rig pinned
// task 87's claim that a point-blank Hadouken HIT leaves its shooter time to land a left/right
// swing before the target's 0.65 s stun ends. It was a tripwire: a retune of the commitment, the
// swing wind-up or the projectile speed turned it red. Task 4 raised the Hadouken commitment from
// 0.3 s (18 ticks) to 0.875 s (53 ticks) on every shot, as the punish window for a blocked shot,
// and that made the combo 32 ticks short: the shooter Idle on tick 54, its fresh swing connecting
// on tick 73, the stun over on tick 41. The user chose to DROP the combo and to keep both the
// 53-tick lock and the 0.65 s stun, so the follow-up rig went with the claim. It was NOT inverted
// into a "the combo cannot happen" pin: the combo was given up as a cost, not made a requirement,
// and the two numbers that rule it out are already pinned absolutely
// (DAttack.AttackTransitions.CommitmentIs45Ticks, and the 0.65 line in
// HitRouting.ProjectileHitStunsInPlace). See DAttackMachineSimulation-rationale.md §15.
// ⚠ [og-attackstatetransition-cleanup task 6, user 2026-10-04] The lock is now 0.74167 s (45
// ticks). The combo is still out: re-measured with the retired rig, the shooter is Idle on tick
// 46 and its swing connects on tick 65, 24 ticks after the stun ended on 41. It would need a
// lock of at most 20 ticks.
//
// WHAT IS LEFT is the shot alone, which never depended on the combo: the hit is routed on exactly
// one tick (the end-to-end pin BrawlerProjectileHitDetection-guards.md G-01's poison record
// names), the slot ends with endReason 2 on the contact tick, the target enters HitFlinch on that
// tick, never moves, and stays stunned for the authored lockoutDuration, measured in ticks.
//
// ⭐ WHY POINT-BLANK. The shot is born 60 cm ahead (spawnForwardOffset), and its 40 cm collider
// touches the target's 42 cm capsule at 82 cm of separation, so one centimetre outside the melee
// annulus the two already overlap when the slot spawns and the hit lands on the shot's first live
// tick: the shortest flight the geometry admits. (The annulus bound itself was chosen for the
// retired follow-up, whose swing had to be able to reach the target.)
//
// ⚠ [og-netcode-v2-field-defects task 17, user ruling 2026-09-24] THE FLINCH MOVED ONE TICK
//   EARLIER: 3 -> 2, and it now ends on 41, not 42. The contact tick (2) and the slot's endTick (2)
//   did not move. brawlerHitDetection's projectile pass checks the slot at its closed-form position
//   on the step's OWN tick, in that step's pre-integrate pass, and routes the hit in the same pass,
//   so the target reacts in integrate(2). The routed sample moved from 2 to 1 as well: this rig's
//   sample t holds the pass run at the end of tick t, which is pre(t+1).
//
// ⚠ WHAT THIS CASE STILL CANNOT SEE, beyond the four limits listed at the harness: the
//   overlap is a 2-D circle test against the target's CURRENT position, which is exact for
//   this geometry (the shot flies at z = 50, the target capsule spans z 10..202) and would
//   not be for a target on a ledge.
// ===========================================================================
TEST_CASE("HitRouting.ProjectilePointBlankHitStunsOnce", "[SimulatableBrawler][HitRouting]")
{
    using namespace hitRoutingTests;
    using namespace hitRoutingTests::endToEnd;

    // The Hadouken cannot be fired on tick 0: a slot's `spawnTick == 0` IS its free marker.
    constexpr int kFireTick = 1;

    // The shot alone. Nothing follows it up, so the flinch it ends on is the PURE dwell of the
    // projectile's own stun.
    FEndToEndRig shotRig;
    const float pointBlank = shotRig.staticData.m_attackCircle.getInnerRadius() + 0.01f;
    shotRig.setTargetDistance(pointBlank);
    shotRig.hadoukenOnTick = kFireTick;
    shotRig.run(120);

    int projectileHitAt   = -1;
    int enteredFlinchAt   = -1;
    int leftFlinchAt      = -1;
    for (const TickSample& s : shotRig.samples)
    {
        if (projectileHitAt < 0 && s.wasHitThisTick)       projectileHitAt = int(s.tick);
        if (projectileHitAt < 0) continue;
        if (enteredFlinchAt < 0 && s.targetMachine == DAttackState::HitFlinch)
            enteredFlinchAt = int(s.tick);
        if (enteredFlinchAt >= 0 && leftFlinchAt < 0
            && s.targetMachine != DAttackState::HitFlinch)
            leftFlinchAt = int(s.tick);
    }

    INFO("shot: fired on tick " << kFireTick << ", spawnTick "
         << shotRig.samples[std::size_t(kFireTick)].projectileSpawnTick
         << ", spawn x " << shotRig.samples[std::size_t(kFireTick)].projectilePos.x
         << " m, target at " << pointBlank << " m, contact radius "
         << shotRig.query.projectileContactRadius << " m");
    INFO("shot: routed hit on tick " << projectileHitAt << "; HitFlinch " << enteredFlinchAt
         << " -> " << leftFlinchAt << "; routing fired on " << shotRig.hitTickCount()
         << " tick(s)");

    // PREMISES: the shot really was a projectile hit (endReason 2, the hit outcome routing
    // branch 3 admits), it landed once, and it stunned.
    // [og-netcode-v2-field-defects task 17] Sample t holds the pass run at the end of tick t,
    // pre(t+1), and that pass checks the shot at its tick-(t+1) position: so the CONTACT tick is
    // the routed sample + 1. It was the routed sample itself while the shooter's integrate
    // detected. Three pins moved with that and are re-quoted here: `projectileHitAt > kFireTick`
    // (now contactTick > kFireTick), and the slot's endReason/endTick read at the contact tick.
    const int contactTick = projectileHitAt + 1;
    REQUIRE(contactTick > kFireTick);
    REQUIRE(shotRig.hitTickCount() == 1u);
    REQUIRE(shotRig.samples[std::size_t(contactTick)].projectileEndReason == 2u);
    REQUIRE(shotRig.samples[std::size_t(contactTick)].projectileEndTick
            == std::uint32_t(contactTick));
    REQUIRE(enteredFlinchAt == projectileHitAt + 1);
    REQUIRE(enteredFlinchAt == contactTick);   // [task 17] the reaction lands on the contact tick
    REQUIRE(leftFlinchAt > enteredFlinchAt);
    // A stun carries no speed: the body does not move, at any tick of the run.
    for (const TickSample& s : shotRig.samples)
    {
        INFO("tick " << s.tick);
        REQUIRE(glm::length(simFrame::forwardRight(s.targetVelocity))
                == Catch::Approx(0.f).margin(1e-6f));
    }

    // THE DWELL, measured from the hit tick, against the authored spec. The absolute 0.65 pin is
    // in HitRouting.ProjectileHitStunsInPlace.
    const HitReactionSpec& spec = shotRig.staticData.m_projectileHitReaction;
    const float stunSpan = float(leftFlinchAt - projectileHitAt) * kDt;
    INFO("stun span from the hit tick " << stunSpan << " s against an authored "
         << spec.lockoutDuration << " s");
    REQUIRE(spec.kind == HitReactionKind::Stun);
    REQUIRE(stunSpan >= spec.lockoutDuration);
    REQUIRE(stunSpan <= spec.lockoutDuration + 3.f * kDt);
}

// ===========================================================================
// ⭐⭐ [movement-sim task 88] AC 2 -- THE SAME-TICK CASE, RE-DERIVED ON THE PRE-INTEGRATE TREE.
//
// Detection and routing both run in preIntegrate(t) over the end state of t-1
// (og-netcode-v2-field-defects tasks 9, 17, 20). The target's machine enters HitFlinch only in
// integrate(t), which consumes that pass's slice. So:
//   * a melee hit and a projectile hit detected in the SAME pass are routed before either reaches
//     the machine -> the projectile reads a non-flinching target and STAYS A STUN;
//   * a projectile detected in the NEXT pass reads HitFlinch and converts.
// ⛔ Do not "fix" the first bullet. It is the deterministic consequence of the reduction's
// position, and this case exists so nobody changes it by accident.
// ===========================================================================
TEST_CASE("HitRouting.ProjectileOnFlinchSameTickStaysAStun", "[SimulatableBrawler][HitRouting]")
{
    using namespace hitRoutingTests;
    using namespace hitRoutingTests::endToEnd;

    // 1. THE TIMING PREMISE, MEASURED END TO END. `samples[t]` is recorded after the pass
    //    pre(t+1) and before integrate(t+1), and neither detection nor routing writes the machine
    //    state, so `samples[t].targetMachine` IS what that pass's branch 3 reads.
    {
        FEndToEndRig rig;   // the right swing: a knockback
        rig.run(24);
        int meleeRoutedAt = -1;
        for (const TickSample& s : rig.samples)
            if (meleeRoutedAt < 0 && s.wasHitThisTick) meleeRoutedAt = int(s.tick);
        INFO("melee routed in the pass of sample " << meleeRoutedAt << "; machine there "
             << int(rig.samples[std::size_t(meleeRoutedAt)].targetMachine) << ", next "
             << int(rig.samples[std::size_t(meleeRoutedAt + 1)].targetMachine));
        REQUIRE(meleeRoutedAt >= 0);
        REQUIRE(rig.samples[std::size_t(meleeRoutedAt)].reactionKind == HitReactionKind::Knockback);
        // The pass that routes the melee reads a target that is NOT flinching...
        REQUIRE(rig.samples[std::size_t(meleeRoutedAt)].targetMachine != DAttackState::HitFlinch);
        // ...and the very next pass reads one that is.
        REQUIRE(rig.samples[std::size_t(meleeRoutedAt + 1)].targetMachine == DAttackState::HitFlinch);
    }

    // 2. THE SAME PASS: a melee knockback and a projectile hit on the same idle target, routed
    //    together. The projectile stays a Stun.
    //    ⚠ MEASURED SIDE EFFECT (pre-existing, not introduced by task 88): branch 3 runs after
    //    branch 2 and resolveHitReaction OVERWRITES the slice, so the melee's knockback is
    //    replaced by the projectile's stun -- last writer wins. Pinned here as observed; not
    //    changed.
    {
        FRoutingRig rig;
        rig.setPosition(0u, glm::vec3(0.f));
        rig.setPosition(1u, glm::vec3(0.f, 0.f, -1.f));
        rig.setMachineState(1u, DAttackState::Idle, HitReactionKind::Stun);
        rig.setSequence(0u, dAttackDirection::kRightSequenceId);
        rig.raiseRadialHit(0u, 1u);
        rig.raiseProjectileHit(0u, 1u, glm::vec3(0.f, 0.f, -1.f));
        rig.route(19u);

        const brawlerHitRouting::derivedState::InboundHit& slice = rig.inbound(1u);
        INFO("same pass: kind=" << int(slice.reactionKind) << " speed=" << slice.knockbackSpeed
             << " dwell=" << slice.flinchDuration);
        REQUIRE(slice.wasHitThisTick);
        REQUIRE(slice.reactionKind == HitReactionKind::Stun);
        REQUIRE(slice.knockbackSpeed == 0.f);
        REQUIRE(slice.flinchDuration == Catch::Approx(0.65f).margin(1e-6f));
    }

    // 3. THE NEXT PASS: the machine has now entered HitFlinch (as step 1 measured), so the
    //    projectile converts.
    {
        FRoutingRig rig;
        rig.setPosition(0u, glm::vec3(0.f));
        rig.setPosition(1u, glm::vec3(0.f, 0.f, -1.f));
        rig.setMachineState(1u, DAttackState::HitFlinch, HitReactionKind::Knockback);
        rig.raiseProjectileHit(0u, 1u, glm::vec3(0.f, 0.f, -1.f));
        rig.route(20u);
        REQUIRE(rig.inbound(1u).reactionKind == HitReactionKind::Knockback);
        REQUIRE(rig.inbound(1u).knockbackSpeed
                == Catch::Approx(rig.staticData.m_projectileHitOnFlinchReaction.knockbackSpeed)
                       .margin(1e-6f));
    }
}

// ===========================================================================
// ⭐ [movement-sim task 88] END TO END: a forward/overhead STUN, then a Hadouken while the target is
// still stunned. The second hit must LAUNCH the target along the shot's travel direction (+X).
// The control arm fires the same Hadouken at an IDLE target and must still stun it.
// ⚠ Only the STUNNED half of "either kind" is reachable here: a knockback moves the target off
// the shot's line in this rig, so the sliding half is pinned on the posed rig above.
// ===========================================================================
TEST_CASE("HitRouting.ProjectileOnStunnedTargetLaunchesEndToEnd", "[SimulatableBrawler][HitRouting]")
{
    using namespace hitRoutingTests;
    using namespace hitRoutingTests::endToEnd;

    // After sequence 4 the attacker is Idle from tick 33 (HitRouting.StunHitFiresOnce) and the
    // stun holds the target in HitFlinch to tick 63 (58 before the user's 0.72 s, b8f6086) -- 40
    // sits inside both with margin, and both
    // premises are re-measured below rather than trusted.
    constexpr int kFireTick = 40;

    auto firstHitFrom = [](const FEndToEndRig& rig, int fromTick)
    {
        for (const TickSample& s : rig.samples)
            if (int(s.tick) >= fromTick && s.wasHitThisTick) return int(s.tick);
        return -1;
    };

    // --- CONTROL: the shot alone, target Idle -> the authored Stun.
    {
        FEndToEndRig rig;
        rig.hadoukenOnTick = kFireTick;
        rig.run(kFireTick + 20);
        const int shotAt = firstHitFrom(rig, 0);
        INFO("control: shot routed at sample " << shotAt);
        REQUIRE(shotAt > kFireTick - 1);
        REQUIRE(rig.hitTickCount() == 1u);
        REQUIRE(rig.samples[std::size_t(shotAt)].targetMachine == DAttackState::Idle);
        REQUIRE(rig.samples[std::size_t(shotAt)].reactionKind == HitReactionKind::Stun);
        REQUIRE(rig.samples[std::size_t(shotAt)].knockbackSpeed == 0.f);
    }

    // --- THE CASE: stun first, then the shot.
    FEndToEndRig rig;
    rig.attackerStick = glm::vec2(0.f);         // forward -> sequence 4, the stun row
    rig.hadoukenOnTick = kFireTick;
    rig.meleeOnTickZeroWithHadouken = true;
    rig.run(kFireTick + 30);

    const int meleeAt = firstHitFrom(rig, 0);
    const int shotAt  = firstHitFrom(rig, meleeAt + 1);
    INFO("melee routed at sample " << meleeAt << ", shot routed at sample " << shotAt
         << "; attacker at fire-1 " << int(rig.samples[std::size_t(kFireTick - 1)].attackerMachine));
    REQUIRE(meleeAt >= 0);
    REQUIRE(rig.samples[std::size_t(meleeAt)].reactionKind == HitReactionKind::Stun);
    // PREMISE: the attacker is Idle on the tick before the fire tick, so the Hadouken fires.
    REQUIRE(rig.samples[std::size_t(kFireTick - 1)].attackerMachine == DAttackState::Idle);
    REQUIRE(shotAt > kFireTick - 1);
    REQUIRE(rig.hitTickCount() == 2u);

    const TickSample& shot = rig.samples[std::size_t(shotAt)];
    INFO("shot pass: target machine " << int(shot.targetMachine) << " kind "
         << int(shot.reactionKind) << " speed " << shot.knockbackSpeed << " dir ("
         << shot.hitDirectionXY.x << ", " << shot.hitDirectionXY.y << ")");
    // PREMISE: the pass read a STUNNED target.
    REQUIRE(shot.targetMachine == DAttackState::HitFlinch);
    // THE CLAIM: launched, at the on-flinch spec's speed (1789 since the user's d20fa81; the
    // absolute pin is HitRouting.ProjectileOnFlinchLaunchesElseStuns), along the shot's travel
    // (+X, away from the shooter).
    const float onFlinchSpeed = rig.staticData.m_projectileHitOnFlinchReaction.knockbackSpeed;
    REQUIRE(shot.reactionKind == HitReactionKind::Knockback);
    REQUIRE(shot.knockbackSpeed == Catch::Approx(onFlinchSpeed).margin(1e-6f));
    REQUIRE(shot.hitDirectionXY.x == Catch::Approx(1.f).margin(1e-5f));
    REQUIRE(shot.hitDirectionXY.y == Catch::Approx(0.f).margin(1e-5f));

    // ...and the target's movement sim carries it out on the next integrate: it moves +X.
    const TickSample& after = rig.samples[std::size_t(shotAt + 1)];
    INFO("after: velocity (" << after.targetVelocity.x << ", " << after.targetVelocity.y
         << ") machine " << int(after.targetMachine));
    REQUIRE(after.targetMachine == DAttackState::HitFlinch);
    REQUIRE(simFrame::forwardRight(after.targetVelocity).x == Catch::Approx(onFlinchSpeed).margin(0.01f));
    REQUIRE(simFrame::forwardRight(after.targetVelocity).y == Catch::Approx(0.f).margin(1.0000001e-5f));
}

#endif // WITH_LOW_LEVEL_TESTS
