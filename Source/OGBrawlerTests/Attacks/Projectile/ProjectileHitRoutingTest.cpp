// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

// ============================================================================
// THE HIT-ROUTING SYSTEM IS THE SINGLE RESOLVER  [movement-sim task 27]
//
// SUBJECT: `brawlerHitRouting::System::preIntegrate` (postIntegrate until og-netcode-v2-field-
// defects task 20 moved the pass into the consuming tick) -- specifically the part task 27 added. The
// routing pass already turned a projectile impact (or the other attack's overlap) into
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

#include "OGBrawler/Attacks/Projectile/ProjectileHitDetectionSystem.h"
#include "OGBrawler/Attack/BrawlerHitRoutingSystem.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "../../BrawlerTestInputs.h"
#include "OGBrawler/Attack/HitReaction.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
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
// the attacker's projectile slots with their per-tick outcomes (`detectedThisTick[]`) and the target's inbound slice.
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
        auto sorted = makeSystemView<brawlerProjectile::HitDetectionPreIntegrate>(storage).of<SimulatableBrawler>().sortedById();
        const brawlerAttack::HitTargets targets(sorted);
        for (auto& attacker : sorted)
            brawlerProjectile::reportHits(attacker, targets, staticData,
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


} // namespace
} // namespace hitRoutingTests

// ---------------------------------------------------------------------------
// The projectile STUNS -- user ruling 2026-09-12 -- and the `spawnDir` rule stays testable.
// [movement-sim task 27]
// ---------------------------------------------------------------------------
TEST_CASE("HitRouting.ProjectileHitStunsInPlace", "[SimulatableBrawler][HitRouting]")
{
    using namespace hitRoutingTests;

    // 1. AS AUTHORED: a stun, 0.65 s (task 86; 0.3 s before it), no speed, no direction --
    //    even though the two characters are metres apart and a direction was therefore
    //    computable.
    {
        FRoutingRig rig;
        REQUIRE(rig.staticData.m_projectileHitReaction.kind == HitReactionKind::Stun);
        rig.setPosition(0u, glm::vec3(0.f));
        rig.setPosition(1u, glm::vec3(0.f, 0.f, -3.f));
        rig.raiseProjectileHit(0u, 1u, glm::vec3(1.f, 0.f, -0.f));
        rig.route(13u);

        const brawlerHitRouting::derivedState::InboundHit& slice = rig.inbound(1u);
        INFO("projectile: kind=" << int(slice.reactionKind) << " speed=" << slice.knockbackSpeed
             << " dwell=" << slice.flinchDuration);
        REQUIRE(slice.wasHitThisTick);
        REQUIRE(slice.reactionKind == HitReactionKind::Stun);
        REQUIRE(slice.knockbackSpeed == 0.f);
        REQUIRE(slice.hitDirectionXY == glm::vec2(0.f));
        REQUIRE(slice.flinchDuration
                == Catch::Approx(rig.staticData.m_projectileHitReaction.lockoutDuration)
                       .margin(1e-6f));
        // ⛔⛔ [movement-sim task 87] THE PROJECTILE'S ABSOLUTE PIN, and the line above is
        // exactly why it is needed. Every projectile assertion in this file is RELATIONAL
        // against `m_projectileHitReaction.lockoutDuration`, so all of them FOLLOW that literal
        // wherever it goes -- task 86's reviewer set it back to 0.3f on its own and the whole
        // suite stayed green. A relational assertion cannot see the number it reads move.
        // ⛔ This is the line a human has to retype, and it is deliberately NOT a computed
        // expression: the stun is a HAND-AUTHORED tuning knob (user ruling 2026-09-21) and must
        // never be derived from getDuration(), swingTickCount() or a keyframe time. Task 87
        // chose 0.65 so that a point-blank projectile hit outlasted the shooter's own recovery
        // and left time for a follow-up swing. That combo was DROPPED (og-attackstatetransition-
        // cleanup task 4, user ruling 2026-10-04: the 0.875 s Hadouken commitment leaves it 32
        // ticks short; task 6's 0.74167 s still leaves it 24 short), and the user kept 0.65 as it
        // is. This line only stops the number moving
        // unnoticed. ⚠ The swing's half has had the same pin since task 86
        // (HitRouting.PerAttackReactionTableIsAuthoritative and HitRouting.StunHitFiresOnce).
        REQUIRE(rig.staticData.m_projectileHitReaction.lockoutDuration
                == Catch::Approx(0.65f).margin(1e-6f));

        // ⚠ [og-netcode-v2-field-defects task 17] "A LATER tick must not re-flinch the target"
        // stood here as `rig.route(14u); REQUIRE_FALSE(...wasHitThisTick)`, and it pinned
        // routing's endTick guard. That guard is gone: routing reads the detector's per-pass
        // outcome, and it is the DETECTOR that resets it on every pass (its guards doc G-01)
        // while the shooter's integrate ends the slot in the same step. This rig has no
        // detector, so the property cannot be stated here; it is pinned end to end by
        // HitRouting.ProjectilePointBlankHitStunsOnce (`hitTickCount() == 1`) and by
        // HitDetection.Projectile.AShotEndingOnThePreJumpTickIsRoutedOnceAcrossAHardResync.
    }

    // 2. WITH THE SPEC FLIPPED TO KNOCKBACK IN THE FIXTURE, the direction is the projectile's
    //    `spawnDir` and NOT the position difference -- a projectile shoves you the way it was
    //    travelling, not the way its shooter happens to be standing. The rule is authored-off
    //    today; this arm is what keeps it from rotting unseen until somebody turns it on.
    {
        FRoutingRig rig;
        rig.staticData.m_projectile.m_projectileHitReaction =
            HitReactionSpec{ HitReactionKind::Knockback, 12.f, 0.f };
        rig.setPosition(0u, glm::vec3(0.f));
        rig.setPosition(1u, glm::vec3(0.f, 0.f, -3.f));   // +X apart...
        rig.raiseProjectileHit(0u, 1u, glm::vec3(1.f, 0.f, -0.f));  // ...but fired along +Y
        rig.route(13u);

        const brawlerHitRouting::derivedState::InboundHit& slice = rig.inbound(1u);
        INFO("flipped spec: dir=(" << slice.hitDirectionXY.x << ", " << slice.hitDirectionXY.y
             << ") dwell=" << slice.flinchDuration);
        REQUIRE(slice.reactionKind == HitReactionKind::Knockback);
        REQUIRE(slice.knockbackSpeed == Catch::Approx(12.f).margin(1e-6f));
        REQUIRE(slice.hitDirectionXY.x == Catch::Approx(0.f).margin(1e-5f));
        REQUIRE(slice.hitDirectionXY.y == Catch::Approx(-1.f).margin(1e-5f));
        // ...and the dwell is derived from the flipped speed, not from the shipped 2000.
        REQUIRE(slice.flinchDuration
                == Catch::Approx(12.f / rig.launchDecel()).margin(1e-6f));
    }
}

// ---------------------------------------------------------------------------
// [og-netcode-v2-field-defects task 17] BRANCHES 3 AND 4 ROUTE THIS PASS'S PROJECTILE OUTCOME, ON
// EVERY STEP KIND, WITH NO TICK ARITHMETIC.
// ⚠ RETIRED HERE: `HitRouting.ProjectileEndsAreRoutedFromTheLastIntegratedTickOnEveryStepKind`
// (task 20 Rework (1)). It pinned a per-step-kind table of how far back routing had to look for
// a projectile slot's endTick (Normal/resim/Stall 1, Skip 2, tick 0 and a Skip to 1 nothing).
// Task 17 removed that lookup at the user's ruling ("a system must not need to know which tick
// ran last"): the detector produces the outcome in this same pass and routing reads it, so the
// table has no subject. Its Skip section is re-homed below and its other rows become the same
// one-line statement: whatever the step kind, the outcome of this pass is routed.
// [og-attackstatetransition-cleanup task 4] BRANCH 4 IS GONE. A blocked projectile no longer recoils
// its shooter (user ruling 2026-10-03), so routing writes nothing for a BlockedByGuard outcome and
// `wasProjectileBlockedThisTick` left the slice. The block column now pins the opposite: on every
// step kind a blocked shot leaves its shooter's slice untouched (the slot itself still ends with
// endReason 4 in the projectile integrate, which this rig does not run). The shooter of the block
// moved from character 1 to character 0, so the hit on character 1 cannot mask it.
// ---------------------------------------------------------------------------
TEST_CASE("HitRouting.ProjectileOutcomeIsRoutedWhateverTheStepKind",
          "[SimulatableBrawler][HitRouting]")
{
    using namespace hitRoutingTests;
    constexpr std::uint32_t L = 12u;

    struct Routed { bool hit; bool blockRoutedNothing; };
    // Character 0 shoots character 1 (branch 3); character 0's other shot is blocked (no branch).
    auto routeOnce = [](const SimulationTimeStep& step)
    {
        FRoutingRig rig;
        rig.raiseProjectileHit(0u, 1u, glm::vec3(0.f, 0.f, -1.f));
        rig.raiseProjectileBlock(0u);
        rig.routeStep(step);
        const brawlerHitRouting::derivedState::InboundHit& shooter = rig.inbound(0u);
        return Routed{ rig.inbound(1u).wasHitThisTick,
                       !shooter.wasHitThisTick && !shooter.wasGuardBlockedThisTick };
    };

    struct Kind { const char* name; SimulationTimeStep step; };
    const Kind kinds[] = {
        { "Normal",                         SimulationTimeStep(L + 1u, false, StepKind::Normal, kDt) },
        { "first resim step",               SimulationTimeStep(L + 1u, true,  StepKind::Normal, kDt) },
        { "Skip (re-homed from task 20)",   SimulationTimeStep(L + 2u, false, StepKind::Skip,   kDt) },
        { "Stall",                          SimulationTimeStep(L,      false, StepKind::Stall,  kDt) },
        { "HardResync, built as Normal",    SimulationTimeStep(L + 9u, false, StepKind::Normal, kDt) },
        { "tick 0",                         SimulationTimeStep(0u,     false, StepKind::Normal, kDt) },
        { "Skip to tick 1",                 SimulationTimeStep(1u,     false, StepKind::Skip,   kDt) },
    };
    for (const Kind& kind : kinds)
    {
        const Routed on = routeOnce(kind.step);
        INFO(kind.name << ": hit=" << on.hit << " blockRoutedNothing=" << on.blockRoutedNothing);
        CHECK(on.hit);
        CHECK(on.blockRoutedNothing);
    }

    // And nothing is routed from a slot the pass found nothing for, on any of them.
    for (const Kind& kind : kinds)
    {
        FRoutingRig rig;
        rig.routeStep(kind.step);
        INFO(kind.name << " with no outcome");
        CHECK_FALSE(rig.inbound(1u).wasHitThisTick);
        CHECK_FALSE(rig.inbound(1u).wasGuardBlockedThisTick);
    }
}


// ===========================================================================
// ⭐⭐ [movement-sim task 88] A PROJECTILE THAT HITS A FLINCHING TARGET LAUNCHES IT.
//
// Routing branch 3 selects the projectile's spec from the TARGET's machine state as the previous
// tick left it: `m_currentState == HitFlinch` (either reaction kind -- user ruling 2026-09-21)
// selects `m_projectileHitOnFlinchReaction` (Knockback), anything else the authored Stun. Task 88
// designed its speed as 2000 (the side swings' knockback's); the user committed it as 1789 in og-brawler
// d20fa81 (1789^2 / (2 * 4000) = 400 cm of travel against the side swings' 500 cm).
// The launch direction is the projectile's own travel direction (`spawnDir`), which branch 3
// already passed and a Stun discards.
//
// ⛔ AC 3: THE ABSOLUTE PIN. Every other assertion here could be written relationally against the
// spec, and a relational assertion FOLLOWS the literal wherever it moves (task 87 finding N-4).
// The literal lines below are the ones a human has to retype; they were seen to go red when the
// spec's kind and, separately, its speed were mutated (impl/impl_notes_projhit_88.md).
// ===========================================================================
TEST_CASE("HitRouting.ProjectileOnFlinchLaunchesElseStuns", "[SimulatableBrawler][HitRouting]")
{
    using namespace hitRoutingTests;

    // 1. THE ABSOLUTE PIN on the hand-authored spec. NOT a computed expression.
    {
        FRoutingRig rig;
        const HitReactionSpec& onFlinch = rig.staticData.m_projectileHitOnFlinchReaction;
        INFO("m_projectileHitOnFlinchReaction: kind=" << int(onFlinch.kind)
             << " speed=" << onFlinch.knockbackSpeed << " lockout=" << onFlinch.lockoutDuration);
        REQUIRE(onFlinch.kind == HitReactionKind::Knockback);
        // Retyped 2000.f -> 1789.f for the user's d20fa81 (og-netcode-v2-field-defects task 28).
        REQUIRE(onFlinch.knockbackSpeed == Catch::Approx(17.89f).margin(1e-6f));
        REQUIRE(onFlinch.lockoutDuration == Catch::Approx(0.f).margin(1e-6f));
    }

    // 2. ALL FIVE TARGET STATES through the real routing pass. The shooter and target are +X
    //    apart and the shot travels +Y, so a Knockback direction of +Y can only be `spawnDir`,
    //    never the position difference.
    struct Row
    {
        const char*     what;
        DAttackState    state;
        HitReactionKind priorReaction;   // the machine's m_hitReaction -- must NOT matter
        HitReactionKind expected;
    };
    const Row rows[] = {
        { "Idle",                  DAttackState::Idle,        HitReactionKind::Stun,      HitReactionKind::Stun      },
        { "Attacking",             DAttackState::Attacking,   HitReactionKind::Stun,      HitReactionKind::Stun      },
        { "GuardFlinch",           DAttackState::GuardFlinch, HitReactionKind::Stun,      HitReactionKind::Stun      },
        { "GuardFlinch, prior KB", DAttackState::GuardFlinch, HitReactionKind::Knockback, HitReactionKind::Stun      },
        { "HitFlinch (stunned)",   DAttackState::HitFlinch,   HitReactionKind::Stun,      HitReactionKind::Knockback },
        { "HitFlinch (sliding)",   DAttackState::HitFlinch,   HitReactionKind::Knockback, HitReactionKind::Knockback },
    };
    for (const Row& row : rows)
    {
        FRoutingRig rig;
        rig.setPosition(0u, glm::vec3(0.f));
        rig.setPosition(1u, glm::vec3(0.f, 0.f, -3.f));
        rig.setMachineState(1u, row.state, row.priorReaction);
        rig.raiseProjectileHit(0u, 1u, glm::vec3(1.f, 0.f, -0.f));
        rig.route(13u);

        const brawlerHitRouting::derivedState::InboundHit& slice = rig.inbound(1u);
        INFO(row.what << ": kind=" << int(slice.reactionKind) << " speed=" << slice.knockbackSpeed
             << " dwell=" << slice.flinchDuration << " dir=(" << slice.hitDirectionXY.x << ", "
             << slice.hitDirectionXY.y << ")");
        REQUIRE(slice.wasHitThisTick);
        REQUIRE(slice.reactionKind == row.expected);
        if (row.expected == HitReactionKind::Knockback)
        {
            // Relational: block 1 is the one absolute pin on the speed.
            const HitReactionSpec& onFlinch = rig.staticData.m_projectileHitOnFlinchReaction;
            REQUIRE(slice.knockbackSpeed == Catch::Approx(onFlinch.knockbackSpeed).margin(1e-6f));
            REQUIRE(slice.hitDirectionXY.x == Catch::Approx(0.f).margin(1e-5f));
            REQUIRE(slice.hitDirectionXY.y == Catch::Approx(-1.f).margin(1e-5f));
            // The dwell resolves as a swing's knockback does: max(lockout 0, speed / launchDecel).
            REQUIRE(slice.flinchDuration
                    == Catch::Approx(onFlinch.knockbackSpeed / rig.launchDecel()).margin(1e-6f));
            // ...and absolutely, at the shipped pair: 1789 / 4000 = 0.44725 s (0.5 s at task
            // 88's 2000). Retyped for the user's d20fa81 (og-netcode-v2-field-defects task 28).
            REQUIRE(slice.flinchDuration == Catch::Approx(0.44725f).margin(1e-6f));
        }
        else
        {
            REQUIRE(slice.knockbackSpeed == 0.f);
            REQUIRE(slice.hitDirectionXY == glm::vec2(0.f));
            REQUIRE(slice.flinchDuration == Catch::Approx(0.65f).margin(1e-6f));
        }
        // The choice reads the TARGET, never the shooter: the shooter's slice is untouched.
        REQUIRE_FALSE(rig.inbound(0u).wasHitThisTick);
    }

    // 3. The SHOOTER's state does not select anything: a flinching shooter's shot still stuns an
    //    idle target.
    {
        FRoutingRig rig;
        rig.setMachineState(0u, DAttackState::HitFlinch, HitReactionKind::Knockback);
        rig.setMachineState(1u, DAttackState::Idle, HitReactionKind::Stun);
        rig.raiseProjectileHit(0u, 1u, glm::vec3(0.f, 0.f, -1.f));
        rig.route(13u);
        REQUIRE(rig.inbound(1u).reactionKind == HitReactionKind::Stun);
    }
}

// ---------------------------------------------------------------------------
// [og-brawler-feature-separation P5] THE PROJECTILE REPORT SKIPS A HIT ON THE SHOOTER ON ITS OWN. Routing's own
// self-hit filter would hide this skip from any routed case, so this case reads the shooter's reported events,
// before routing. Since P5 the skip compares the target's id with the shooter's (it compared pointers before).
// ---------------------------------------------------------------------------
TEST_CASE("ProjectileReport.AHitOnTheShooterIsNotReported", "[SimulatableBrawler][DAttack]")
{
    using namespace hitRoutingTests;

    FRoutingRig rig;
    rig.setPosition(0u, glm::vec3(0.f));
    rig.setPosition(1u, glm::vec3(0.f, 0.f, -3.f));
    const brawlerHitRouting::derivedState::ReportedHits& reported =
        rig.brawler(0u).getAllState().getDerivedState().get<brawlerHitRouting::derivedState::ReportedHits>();

    // CONTROL: the same shot posed on the other character is reported.
    rig.raiseProjectileHit(0u, 1u, glm::vec3(1.f, 0.f, -0.f));
    rig.reportPosedHits();
    REQUIRE(reported.events.size() == 1u);
    REQUIRE(reported.events[0].targetRootBodyId.value == rig.rootBodyId(1u).value);

    // THE CASE: the shooter's own root body.
    rig.brawler(0u).editAllState().editDerivedState().edit<brawlerHitRouting::derivedState::ReportedHits>().events.clear();
    rig.raiseProjectileHit(0u, 0u, glm::vec3(1.f, 0.f, -0.f));
    rig.reportPosedHits();
    REQUIRE(reported.events.empty());
}

#endif // WITH_LOW_LEVEL_TESTS
