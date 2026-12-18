// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"
#include "OGBrawler/SimulatableBrawler.h"
#include "../../BrawlerTestInputs.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
// [Task 36] InvalidAttackSequenceId / kHadoukenSequenceSentinel relocated here; this TU
// references both constants directly (transitively visible, but made explicit).
#include "OGBrawler/Attack/AttackId.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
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

// ===========================================================================
// THE HIT-REACTION LOCKOUT IS THE MACHINE'S  [movement-sim task 27]
//
// USER RULING 2026-09-12, asked whether a brawler can attack while being knocked back:
// "No, and it should also block guarding."
//
// ⭐⭐ WHY THIS LIVES IN THE MACHINE AND NOT BEHIND A MOVEMENT FLAG, and it is the
// architecture that decides it rather than taste: `ExecutionOrder` is machine -> guard -> projectile
// -> radial -> ring-out -> movement LAST, and movement declares `ExternalDeps<const machine::State&>`, so
// the machine CANNOT read movement's value OF THIS TICK. A `const` start-of-tick read of movement's
// `State` would pass og-simulation's list check (the machine declares `IntegratesBefore` movement), and
// `Character.SubSimulationOrder.TheCapsuleReadersDeclareNoMovementStateRead` pins it out. A lockout that gates
// attacking AND guarding AND the body has to live where all three can see it. `HitFlinch` already
// is that state: the veto sits ahead of the switch so attack input is refused, and
// `DAttackGuardSimulation` disables every guard shape whenever `m_currentState != Idle`.
//
// ⛔ WHAT TASK 27 CHANGES HERE, and the two things that would otherwise be silently wrong:
//   * the dwell is `State::m_flinchDuration`, resolved PER HIT by `brawlerHitRouting::System`
//     from the attacking sequence's `HitReactionSpec` -- never the old universal 0.3 s, and never
//     a typed constant derived from movement constants the machine cannot see (task 16 turns those
//     into cvar reads, so a typed constant would desynchronise the day one changed);
//   * the `!= HitFlinch` condition is GONE from the hit veto, so every hit RE-ENTERS and REPLACES.
//     Kept, that condition ends the lockout `flinchDuration` after hit ONE while the body is still
//     sliding from hit TWO -- which is the attacking-mid-flight window the lockout exists to close.
// ===========================================================================

namespace integrate3tests
{
namespace
{
// One character, driven a tick at a time, with the routing pass's role played by hand: a test
// writes the WHOLE resolved reaction onto the inbound slice exactly as
// `brawlerHitRouting::System::resolveHitReaction` does, because the machine now copies two of its
// fields into wire `State` and dwells on one of them.
struct FMachineRig
{
    simulatableBrawler::StaticData staticData;
    SimulatableBrawler            character;
    MockPhysicsAdapter            physAdapter;
    MockSpatialQueryAdapter       queryAdapter;

    static constexpr float kDt = 1.f / 60.f;

    FMachineRig() : character(staticData)
    {
        character.setCharacterBindings({ BodyId{1} });
    }

    const dAttackMachineSimulation::State& machine() const
    {
        return character.getAllState().getState().get<dAttackMachineSimulation::State>();
    }

    // The resolver's own arithmetic, spelled from the SHIPPED spec rather than re-typed: a
    // knockback's dwell is `max(lockoutDuration, knockbackSpeed / launchDecel)` -- the slide time
    // is a FLOOR, by the 2026-09-12 ruling, and an authored lockout may exceed it but never
    // undercut it.
    float resolvedDwell(const HitReactionSpec& spec) const
    {
        return spec.kind == HitReactionKind::Knockback
            ? glm::max(spec.lockoutDuration,
                       spec.knockbackSpeed / staticData.m_movementStaticData.launchDecel)
            : spec.lockoutDuration;
    }

    void deliver(const HitReactionSpec& spec, glm::vec2 directionXY)
    {
        const bool knockback = spec.kind == HitReactionKind::Knockback;
        auto& slice = character.editAllState().editDerivedState()
            .edit<brawlerHitRouting::derivedState::InboundHit>();
        slice.wasHitThisTick = true;
        slice.reactionKind   = spec.kind;
        slice.knockbackSpeed = knockback ? spec.knockbackSpeed : 0.f;
        slice.hitDirectionXY = knockback ? directionXY : glm::vec2(0.f);
        slice.flinchDuration = resolvedDwell(spec);
    }

    // [movement-sim task 84] THE AIM / MOVE / ACTION SEAM. These four defaults are EXACTLY what
    // `tick` hardcoded before this task -- aim east, neutral stick, move-world equal to aim, no
    // matcher action -- so every case written against the old rig is unchanged. Task 84's
    // end-tick cases set them, because the sequence a press selects is
    // `dAttackDirection::classify(aim, moveWorld, stick)` and that is the only way to enter
    // sequences 0 and 1 rather than the neutral-stick forward swing 4.
    glm::vec3     aim = glm::vec3(0.f, 0.f, -1.f);
    glm::vec3     moveWorld = glm::vec3(0.f, 0.f, -1.f);
    glm::vec2     moveStick{ 0.f, 0.f };
    std::uint32_t triggeredActionId = 0u;

    // The radial sub-state, read by task 84's dual-tap case to establish -- from observable state
    // rather than from a log line -- that the machine's `attackTimer < 0.1` branch really ran.
    const dAttackRadialSimulation::State& radial() const
    {
        return character.getAllState().getState().get<dAttackRadialSimulation::State>();
    }

    void tick(unsigned int t, bool attackLeft, bool attackRight = false)
    {
        const glm::vec3 aimDir = aim;
        simulatableBrawler::PlayerInput input = brawlerTestInputs::make({
            .aimDirection       = aimDir,
            .attackLeft         = attackLeft,
            .attackRight        = attackRight,
            .moveStick          = moveStick,
            .moveDirectionWorld = moveWorld,
            .triggeredActionId  = triggeredActionId });
        character.integrate(SimulationTimeStep(t, false, false, false, kDt),
                            input, physAdapter, queryAdapter, staticData);
        // The routing pass owns the one-shot: it clears the whole slice at the top of every tick.
        character.editAllState().editDerivedState()
            .edit<brawlerHitRouting::derivedState::InboundHit>() = brawlerHitRouting::derivedState::InboundHit{};
    }
};
} // namespace
}

// ===========================================================================
// THE ATTACK END TICK  [movement-sim task 84, 2026-09-20]
//
// SUBJECT: `dAttackMachineSimulation::State::m_attackEndTick` -- the absolute sim tick on which
// the machine will next be `Idle`, written ONLY where `integrate3` produces a radial EDGE.
// These three cases drive the WHOLE `SimulatableBrawler`, because the claim is about agreement
// between the machine's prediction and the RADIAL's own float accumulation: `swingTickCount`
// replicates `attackTimer = attackTimer + dt` from `0.f` against `t < getDuration()` STEP FOR
// STEP, and nothing short of running both can show that it does.
// ===========================================================================

namespace integrate3tests
{
namespace
{

// What one swing looked like, observed from OUTSIDE the machine.
struct SwingTrace
{
    unsigned int  entryTick     = 0u;
    DAttackState  entryState    = DAttackState::Idle;
    unsigned int  entrySeq      = InvalidAttackSequenceId;
    std::uint32_t entryEndTick  = 0u;
    // Set when `m_activeAttackSequence` changes while the machine is STILL `Attacking`, i.e. the
    // `Attacking -> Attacking` chain.
    bool          chained       = false;
    unsigned int  chainTick     = 0u;
    unsigned int  chainSeq      = InvalidAttackSequenceId;
    std::uint32_t chainEndTick  = 0u;
    bool          reachedIdle   = false;
    unsigned int  firstIdleTick = 0u;
};

// Press on `t0`, keep the buttons down for `holdTicks` ticks in total (so `holdTicks == 1` means
// the press tick alone), then release and drive until the machine reads `Idle` again.
inline SwingTrace driveOneSwing(FMachineRig& rig, unsigned int t0, bool L, bool R,
                                unsigned int holdTicks, std::uint32_t action,
                                unsigned int maxTicks = 300u)
{
    SwingTrace tr;
    rig.triggeredActionId = action;
    rig.tick(t0, L, R);
    rig.triggeredActionId = 0u;

    tr.entryTick    = t0;
    tr.entryState   = rig.machine().m_currentState;
    tr.entrySeq     = rig.machine().m_activeAttackSequence;
    tr.entryEndTick = rig.machine().m_attackEndTick;

    unsigned int previousSeq = tr.entrySeq;
    for (unsigned int t = t0 + 1u; t < t0 + maxTicks; ++t)
    {
        const bool hold = (t - t0) < holdTicks;
        rig.tick(t, hold && L, hold && R);

        const dAttackMachineSimulation::State& m = rig.machine();
        if (m.m_currentState == DAttackState::Idle)
        {
            tr.reachedIdle   = true;
            tr.firstIdleTick = t;
            break;
        }
        if (m.m_activeAttackSequence != previousSeq)
        {
            tr.chained      = true;
            tr.chainTick    = t;
            tr.chainSeq     = m.m_activeAttackSequence;
            tr.chainEndTick = m.m_attackEndTick;
            previousSeq     = m.m_activeAttackSequence;
        }
    }
    return tr;
}

} // namespace
} // namespace integrate3tests

// ---------------------------------------------------------------------------
// ⭐⭐ THE EXACTNESS PROOF. For every authored sequence, and for the Hadouken, the tick the
// machine PREDICTED on the entry tick is the tick it actually returns to `Idle` on -- not one
// either side. It holds only because `swingTickCount` performs the radial's own float additions
// in the radial's own order: `ceil(duration / dt)` is NOT this number, because `36 x (1/60)`
// accumulated in float lands on a side of `0.6f` no reader can name and the helper must not
// guess. Sequences 2 and 3 are reachable only through the chain (the classifier never selects
// them from `Idle`), so their entry tick is the CHAIN tick and that is where the prediction is
// read.
// ---------------------------------------------------------------------------
TEST_CASE("DAttack.Integrate3.AttackEndTickMatchesTheFirstIdleTick", "[DAttack][AttackSlide]")
{
    using namespace integrate3tests;

    // `classify(aim, moveWorld, stick)`: neutral stick is the forward swing 4; moving 90 deg
    // counter-clockwise of the aim is 1, clockwise is 0. A press with the stick neutral cannot
    // reach 0 or 1, and no press at all can reach 2 or 3.
    struct Route
    {
        const char*   name;
        glm::vec3     moveWorld;
        glm::vec2     moveStick;
        bool          L;
        bool          R;
        unsigned int  holdTicks;      // long enough to queue the chain, where one is wanted
        std::uint32_t action;
        unsigned int  expectSeq;
        bool          expectChain;
        unsigned int  expectChainSeq;
    };

    const Route routes[] = {
        { "seq 4 (forward, neutral stick)",
          glm::vec3(0.f, 0.f, -1.f), glm::vec2(0.f, 0.f),  true, false,  1u, 0u, 4u, false, 0u },
        { "seq 0 (move clockwise of aim)",
          glm::vec3(-1.f, 0.f, -0.f), glm::vec2(0.f, -1.f), true, false,  1u, 0u, 0u, false, 0u },
        { "seq 1 (move counter-clockwise of aim)",
          glm::vec3(1.f, 0.f, -0.f), glm::vec2(0.f, 1.f), false,  true,  1u, 0u, 1u, false, 0u },
        { "seq 2 (chained from 0, attackLeft held past 0.3 s)",
          glm::vec3(-1.f, 0.f, -0.f), glm::vec2(0.f, -1.f), true, false, 24u, 0u, 0u,  true, 2u },
        { "seq 3 (chained from 1, attackRight held past 0.3 s)",
          glm::vec3(1.f, 0.f, -0.f), glm::vec2(0.f, 1.f), false,  true, 24u, 0u, 1u,  true, 3u },
    };

    for (const Route& route : routes)
    {
        FMachineRig rig;
        rig.moveWorld = route.moveWorld;
        rig.moveStick = route.moveStick;

        const SwingTrace tr = driveOneSwing(rig, 1u, route.L, route.R, route.holdTicks, route.action);

        INFO(route.name << ": entryTick=" << tr.entryTick << " entrySeq=" << tr.entrySeq
             << " entryEndTick=" << tr.entryEndTick << " chained=" << (tr.chained ? 1 : 0)
             << " chainTick=" << tr.chainTick << " chainSeq=" << tr.chainSeq
             << " chainEndTick=" << tr.chainEndTick << " firstIdleTick=" << tr.firstIdleTick);

        // PREMISE: the route really selected the sequence it claims to.
        REQUIRE(tr.entryState == DAttackState::Attacking);
        REQUIRE(tr.entrySeq == route.expectSeq);
        REQUIRE(tr.reachedIdle);

        // 1. THE PREDICTION EXISTS AND IS IN THE FUTURE. `k >= 1` for any positive duration, so
        //    the end tick is never the entry tick and never zero.
        REQUIRE(tr.entryEndTick > tr.entryTick);

        if (route.expectChain)
        {
            REQUIRE(tr.chained);
            REQUIRE(tr.chainSeq == route.expectChainSeq);
            // 2a. THE FIRST SWING'S PREDICTION IS THE CHAIN TICK ITSELF -- the chain fires on the
            //     exact tick the machine would otherwise have gone Idle, which is what makes
            //     "the first tick the machine will be Idle" the right definition of the field.
            REQUIRE(tr.entryEndTick == tr.chainTick);
            // 2b. ...and the rewritten prediction is the real end.
            REQUIRE(tr.chainEndTick > tr.chainTick);
            REQUIRE(tr.firstIdleTick == tr.chainEndTick);
        }
        else
        {
            REQUIRE_FALSE(tr.chained);
            // 2. THE WHOLE POINT: predicted == actual, to the tick.
            REQUIRE(tr.firstIdleTick == tr.entryEndTick);
        }
    }

    // THE HADOUKEN -- no radial at all. The machine gates ITSELF on
    // `m_timeInCurrentState < kHadoukenCommitmentSeconds`, accumulating `+= dt` from 0 with the
    // same `<` predicate, and exits on the FIRST tick the sum reaches the window. So its end tick
    // is `tick + swingTickCount(kHadoukenCommitmentSeconds, dt)` with NO `+ 1`: there is no radial
    // whose `Invalid` the machine sees a tick late.
    {
        FMachineRig rig;
        const SwingTrace tr =
            driveOneSwing(rig, 1u, /*L*/ false, /*R*/ false, /*holdTicks*/ 1u,
                          inputSequence::kHadoukenActionId);

        INFO("hadouken: entrySeq=" << tr.entrySeq << " entryEndTick=" << tr.entryEndTick
             << " firstIdleTick=" << tr.firstIdleTick);
        REQUIRE(tr.entryState == DAttackState::Attacking);
        REQUIRE(tr.entrySeq == kHadoukenSequenceSentinel);
        REQUIRE(tr.reachedIdle);
        REQUIRE(tr.entryEndTick > tr.entryTick);
        REQUIRE(tr.firstIdleTick == tr.entryEndTick);
    }
}


#endif // WITH_LOW_LEVEL_TESTS
