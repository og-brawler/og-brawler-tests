// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"
#include "OGBrawler/SimulatableBrawler.h"
#include "BrawlerTestInputs.h"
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

// Helper: build a default character + run one integrate tick with the given input.
// Returns the dAttackMachineSimulation::State after integration.
static dAttackMachineSimulation::State integrateOnce(
    const glm::vec3& aimDirection,
    const glm::vec3& moveDirectionWorld,
    const glm::vec2& moveStick,
    bool attackLeft,
    bool attackRight)
{
    simulatableBrawler::StaticData staticData;
    SimulatableBrawler character(staticData);
    // [Task 33] Stamp fake CharacterBindings (registration normally does this). The default
    // mock resolves any body to identity, so the resolved parentPosition is the origin —
    // identical to the pre-T33 behaviour where integrate read the same identity transform.
    character.setCharacterBindings({ BodyId{1} });

    MockPhysicsAdapter physAdapter;
    MockSpatialQueryAdapter queryAdapter;

    simulatableBrawler::PlayerInput input = brawlerTestInputs::make({
        .aimDirection       = aimDirection,
        .attackLeft         = attackLeft,
        .attackRight        = attackRight,
        .moveStick          = moveStick,
        .moveDirectionWorld = moveDirectionWorld });

    SimulationTimeStep step(0u, false, false, false, 1.f / 60.f);
    character.integrate(step, input, physAdapter, queryAdapter, staticData);

    return character.getAllState().getState().get<dAttackMachineSimulation::State>();
}

} // namespace integrate3tests

// ---------------------------------------------------------------------------
// Per-segment attack-selection tests
// ---------------------------------------------------------------------------

TEST_CASE("DAttack.Integrate3.NoTransitionWithoutAttackInput", "[DAttack][AimRelativeMove]")
{
    using namespace integrate3tests;
    // No attack buttons pressed: state must remain Idle.
    const glm::vec3 aim  = glm::normalize(glm::vec3(0.f, 0.f, -1.f));
    const glm::vec3 move = glm::normalize(glm::vec3(0.f, 0.f, -1.f));
    auto state = integrateOnce(aim, move, glm::vec2(0.f, -1.f), false, false);

    REQUIRE(state.m_currentState == DAttackState::Idle);
    REQUIRE(state.m_activeAttackSequence == InvalidAttackSequenceId);
}

// ---------------------------------------------------------------------------
// [hit-resolution T2] Inbound-hit signal drives HitFlinch
// ---------------------------------------------------------------------------

TEST_CASE("DAttack.Integrate3.InboundHitTransitionsToHitFlinch", "[DAttack][HitFlinch]")
{
    using namespace integrate3tests;

    // T2 acceptance: with the real inbound-hit plain param threaded through the composite,
    // flipping wasHitThisTick=true before a tick must transition the machine into HitFlinch,
    // veto the attack input on that tick, and cancel any active/queued sequences (the T1
    // cancellation behaviour). In production the manager routing pass (T3) owns the flag; here
    // the test plays that role by writing the DerivedState slice directly on the composite —
    // exactly the field SimulatableBrawler::integrate now forwards to integrate3 by-ref.
    // [og-brawler-feature-separation P4b] No call forwards it any more: integrate3 reads the slice from its
    // dependencies (ExternalDerived), and routing's pre hook owns it.

    simulatableBrawler::StaticData staticData;
    SimulatableBrawler character(staticData);
    character.setCharacterBindings({ BodyId{1} }); // fake bindings; mock resolves to origin
    MockPhysicsAdapter physAdapter;
    MockSpatialQueryAdapter queryAdapter;

    const glm::vec3 aim = glm::normalize(glm::vec3(0.f, 0.f, -1.f));
    const float dt = 1.f / 60.f;

    // Drive one composite tick. inboundHit is written onto the composite DerivedState slice
    // BEFORE integrate (playing T3's routing-pass role); attackLeft is held to prove the veto.
    auto runTick = [&](unsigned int tick, bool inboundHit, bool attackLeft)
    {
        // ⚠ [movement-sim task 27] THE DWELL NOW ARRIVES WITH THE HIT. The machine used to
        // dwell on the file-scope `kHitFlinchDuration`; it dwells on `State::m_flinchDuration`,
        // copied from this slice by the veto, because the lockout is per attack. A test that
        // plays the routing pass's role must therefore resolve the WHOLE reaction, not just the
        // bool — and the duration is read from the shipped projectile spec (a Stun at 0.3 s,
        // today's value) rather than re-typed, so this case still measures the authored number.
        auto& slice = character.editAllState().editDerivedState()
            .edit<brawlerHitRouting::derivedState::InboundHit>();
        slice.wasHitThisTick = inboundHit;
        slice.reactionKind   = staticData.m_projectileHitReaction.kind;
        slice.flinchDuration = staticData.m_projectileHitReaction.lockoutDuration;
        simulatableBrawler::PlayerInput input = brawlerTestInputs::make({
            .aimDirection       = aim,
            .attackLeft         = attackLeft,
            .moveDirectionWorld = aim });
        SimulationTimeStep step(tick, false, false, false, dt);
        character.integrate(step, input, physAdapter, queryAdapter, staticData);
        return character.getAllState().getState().get<dAttackMachineSimulation::State>();
    };

    // Tick 0 — inbound hit true WHILE attackLeft held. The veto must win: HitFlinch (not
    // Attacking), and the attack sequence must be cancelled (not started).
    auto state = runTick(0u, /*inboundHit*/ true, /*attackLeft*/ true);
    REQUIRE(state.m_currentState == DAttackState::HitFlinch);
    REQUIRE(state.m_activeAttackSequence == InvalidAttackSequenceId);
    REQUIRE(state.m_queuedAttackSequence == InvalidAttackSequenceId);

    // Ticks 1..15 (< the resolved 0.3 s dwell) — flag cleared, attackLeft still held. The machine
    // must dwell in HitFlinch and ignore the attack input the whole time (input gating).
    for (unsigned int tick = 1; tick <= 15; ++tick)
    {
        state = runTick(tick, /*inboundHit*/ false, /*attackLeft*/ true);
        INFO("hitflinch dwell tick " << tick << " (t=" << tick * dt << "s)");
        REQUIRE(state.m_currentState == DAttackState::HitFlinch);
        REQUIRE(state.m_activeAttackSequence == InvalidAttackSequenceId);
    }

    // Past the resolved dwell the machine exits HitFlinch. With attackLeft released it lands in
    // Idle. (~18 ticks ≈ 0.3 s at 60 Hz; run a few past to catch the exit.)
    bool leftFlinch = false;
    for (unsigned int tick = 16; tick <= 40 && !leftFlinch; ++tick)
    {
        state = runTick(tick, /*inboundHit*/ false, /*attackLeft*/ false);
        if (state.m_currentState != DAttackState::HitFlinch)
            leftFlinch = true;
    }
    REQUIRE(leftFlinch);
    REQUIRE(state.m_currentState == DAttackState::Idle);
}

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
}

// ---------------------------------------------------------------------------
// ⭐⭐ A KNOCKBACK LOCKOUT MAY OUTLAST ITS SLIDE; IT MAY NEVER UNDERCUT IT. The authored
// `lockoutDuration` is a FLOOR-CANDIDATE, not the answer: `max(lockoutDuration, slide)`. Authoring
// 0.8 s buys a grounded beat after the body has stopped; authoring 0.1 s buys nothing, because
// ending the lockout at 0.1 s would hand the attack button back to a character still travelling at
// 1600 cm/s. Both arms are driven on the MACHINE, which is what actually consumes the dwell.
// [movement-sim task 27]
// ---------------------------------------------------------------------------
TEST_CASE("DAttack.Integrate3.KnockbackLockoutCanOutlastSlideButNeverUndercutIt",
          "[DAttack][HitFlinch]")
{
    using namespace integrate3tests;

    FMachineRig rig;
    const float launchDecel = rig.staticData.m_movementStaticData.launchDecel;
    const float speed =
        rig.staticData.m_hitReactions[dAttackDirection::kRightSequenceId].reaction.knockbackSpeed;
    const float slideSeconds = speed / launchDecel;

    // ARM 1 -- AUTHORED LONGER THAN THE SLIDE. The lockout is the authored number.
    {
        const HitReactionSpec grounded{ HitReactionKind::Knockback, speed, 0.8f };
        REQUIRE(rig.resolvedDwell(grounded) == Catch::Approx(0.8f).margin(1e-6f));
        REQUIRE(rig.resolvedDwell(grounded) > slideSeconds);

        rig.deliver(grounded, glm::vec2(1.f, 0.f));
        rig.tick(0u, true);
        REQUIRE(rig.machine().m_flinchDuration == Catch::Approx(0.8f).margin(1e-6f));

        // At 0.6 s the body has been at rest for 0.1 s and the character is STILL locked out --
        // the grounded beat. 36 ticks is 0.6 s.
        for (unsigned int t = 1u; t <= 36u; ++t)
            rig.tick(t, true);
        INFO("grounded beat: timer=" << rig.machine().m_timeInCurrentState
             << " s, slide ended at " << slideSeconds << " s");
        REQUIRE(rig.machine().m_timeInCurrentState > slideSeconds);
        REQUIRE(rig.machine().m_currentState == DAttackState::HitFlinch);
    }

    // ARM 2 -- AUTHORED SHORTER THAN THE SLIDE. The slide wins; the authored number is ignored.
    {
        FMachineRig brief;
        const HitReactionSpec tooShort{ HitReactionKind::Knockback, speed, 0.1f };
        INFO("authored 0.1 s against a " << slideSeconds << " s slide -> resolved "
             << brief.resolvedDwell(tooShort) << " s");
        REQUIRE(brief.resolvedDwell(tooShort) == Catch::Approx(slideSeconds).margin(1e-6f));

        brief.deliver(tooShort, glm::vec2(1.f, 0.f));
        brief.tick(0u, true);
        REQUIRE(brief.machine().m_flinchDuration == Catch::Approx(slideSeconds).margin(1e-6f));

        // At 0.2 s -- twice the authored lockout -- the character is still locked out, because the
        // body is still moving. 12 ticks is 0.2 s.
        for (unsigned int t = 1u; t <= 12u; ++t)
            brief.tick(t, true);
        REQUIRE(brief.machine().m_timeInCurrentState > 0.1f);
        REQUIRE(brief.machine().m_currentState == DAttackState::HitFlinch);
        REQUIRE(brief.machine().m_activeAttackSequence == InvalidAttackSequenceId);
    }

    // ARM 3 -- A STUN IGNORES THE SLIDE TERM ENTIRELY: no knockback speed, so nothing to floor it
    // against, and the authored lockout is the whole answer.
    {
        const HitReactionSpec stun{ HitReactionKind::Stun, 0.f, 0.3f };
        REQUIRE(rig.resolvedDwell(stun) == Catch::Approx(0.3f).margin(1e-6f));
        REQUIRE(rig.resolvedDwell(stun) < slideSeconds);
    }
}

// ===========================================================================
// [og-netcode-v2-field-defects task 7] EVERY [Machine.*] AND [Radial.*] LINE NAMES ITS
// CHARACTER AND ITS TICK.
//
// Inside a resim replay two characters' lines interleave and [CollectInput] is not emitted, so
// a line that relies on adjacency for attribution cannot be attributed at all.
// [task 16] No brawler type carries the id any more: SimulationIntegrationExecutor::integrateAll
// opens a simulationLog::IntegrateScope(storage id, step tick) around each integrate, and
// OGBLOG_G's emitter inserts it after the tag. So the rig registers the WHOLE SimulatableBrawler
// in storage under a non-zero id and steps it through the REAL executor — the set site and the
// read site together — and checks every captured line of both families for
// `] id=<storage id> tick=<the tick being integrated> `. Ticks are deliberately not 0.
// ===========================================================================

TEST_CASE("DAttack.Integrate3.EveryMachineAndRadialLogLineCarriesIdAndTick", "[DAttack][LogAttribution]")
{
    using namespace integrate3tests;

    constexpr unsigned int kCharacterId = 7u;
    constexpr uint32_t kFirstTick = 42u;
    constexpr uint32_t kTickCount = 60u;   // long enough for a swing to start AND finish
    const glm::vec3 aim = glm::vec3(0.f, 0.f, -1.f);

    simulatableBrawler::StaticData staticData;
    SimulatableBrawler character(staticData);
    character.setCharacterBindings({ BodyId{1} });

    MockPhysicsAdapter physAdapter;
    MockSpatialQueryAdapter queryAdapter;
    SimulationObjectStorage<SimulatableBrawler> storage;
    storage.add<SimulatableBrawler>(kCharacterId, std::move(character));
    SimulationIntegrationExecutor<simulatableBrawler::StaticData, MockPhysicsAdapter,
                                  MockSpatialQueryAdapter, SimulatableBrawler>
        executor(storage, staticData, physAdapter, queryAdapter);

    std::vector<std::pair<uint32_t, std::string>> lines;
    uint32_t tickBeingIntegrated = 0u;
    auto previousSink = ::ogblog::g_sink;
    ::ogblog::setGlobal([&](const char* msg) { lines.emplace_back(tickBeingIntegrated, msg); });

    for (uint32_t tick = kFirstTick; tick < kFirstTick + kTickCount; ++tick)
    {
        const bool press = (tick == kFirstTick);
        simulatableBrawler::PlayerInput input = brawlerTestInputs::make({
            .aimDirection = aim,
            .attackLeft   = press });
        decltype(executor)::ResolvedInputsType inputs;
        std::get<std::unordered_map<unsigned int, simulatableBrawler::PlayerInput>>(inputs)
            .emplace(kCharacterId, input);
        tickBeingIntegrated = tick;
        executor.integrateAll(SimulationTimeStep(tick, false, false, false, 1.f / 60.f), inputs);
    }

    ::ogblog::setGlobal(std::move(previousSink));

    std::size_t machineLines = 0, radialLines = 0, sawIdleToAttacking = 0, sawRadialEdge = 0, radialBranchLines = 0;
    for (const auto& [tick, rawLine] : lines)
    {
        // [og-netcode-v2-field-defects task 15] [Radial.branch] is emitted `[Verbose][Radial.branch] ...`.
        // Judge the line after that severity token, or all six branch lines drop out of this check.
        const std::string line = rawLine.rfind("[Verbose]", 0) == 0 ? rawLine.substr(9) : rawLine;
        radialBranchLines += line.rfind("[Radial.branch]", 0) == 0 ? 1 : 0;
        const bool isMachine = line.rfind("[Machine.", 0) == 0;
        const bool isRadial  = line.rfind("[Radial.", 0) == 0;
        if (!isMachine && !isRadial)
            continue;
        machineLines += isMachine ? 1 : 0;
        radialLines  += isRadial ? 1 : 0;
        sawIdleToAttacking += line.find("Idle -> Attacking seq=") != std::string::npos ? 1 : 0;
        sawRadialEdge      += line.rfind("[Radial.setInitialConditions]", 0) == 0 ? 1 : 0;

        const std::string expected =
            "] id=" + std::to_string(kCharacterId) + " tick=" + std::to_string(tick) + " ";
        INFO("line: " << line);
        CHECK(line.find(expected) == line.find(']'));
    }

    // Anti-vacuity: the loop above must have judged both families, including the transition and
    // the radial edge the 2026-09-19 analysis could not attribute.
    CHECK(machineLines > 0);
    CHECK(radialLines > 0);
    CHECK(radialBranchLines > 0);   // task 15: the Verbose-marked branch lines are still judged
    CHECK(sawIdleToAttacking == 1);
    CHECK(sawRadialEdge == 1);
}

#endif // WITH_LOW_LEVEL_TESTS
