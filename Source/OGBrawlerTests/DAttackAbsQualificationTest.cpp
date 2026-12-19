// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

// ⭐ THE TWO SIM HEADERS ARE INCLUDED FIRST, DELIBERATELY, AND MUST STAY FIRST.
//
// [movement-sim task 32] This file asks WHICH OVERLOAD the `abs(float)` calls inside
// og-brawler bind to. In `DAttackRadialSimulation.h` and `DAttackMachineSimulation.h`
// those calls sit inside function TEMPLATES, on operands (`float`, `glm::vec3`) that do
// not depend on the template parameter — so the name is NON-DEPENDENT and is looked up
// at the POINT OF DEFINITION, i.e. against whatever overloads this TU's preprocessor has
// pulled in by the time it reaches the header text, and against nothing that comes after.
// Putting them first therefore measures the MINIMAL include set — the configuration most
// likely to see only `::abs(int)`. If they bind the float overload HERE they bind it in
// every richer TU in this tree, because a later include can only ADD overloads. Move
// these below catch2 and the probe silently starts measuring catch2's include closure.
// ⚠ [movement-sim task 17, from the task-32 review's F-2] "MINIMAL" IS RELATIVE TO THIS TU'S
// OWN INCLUDE LIST, NOT ABSOLUTE. UBT force-includes `SharedPCH.Core….h` ahead of line 1, and
// the reviewer compiled a TU carrying nothing but the probe assertion on this same response
// file: it PASSES, so the PCH alone already supplies the float overload. Ordering the sim
// header first is still the right shape — it is the leanest set this TU can choose, and a
// later include can only ADD overloads — but it does not measure a bare `::abs(int)` world,
// and nothing downstream may be written as if it did.
//
// (This is the technique task 29 established in DAttackGuardSimulationTest.cpp. Ordering
// DAttackRadialSimulation.h before DAttackMachineSimulation.h costs nothing and changes
// nothing: the machine header includes the radial header itself, above its own `abs`
// site, so the machine site's overload set is the same either way.)
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
// [og-netcode-v2-field-defects task 9] THE RADIAL'S abs SITE MOVED HERE, with the rest of hit
// detection, into brawlerHitDetection::detectRadialHits. This header includes
// SimulatableBrawler.h and therefore every sim header, so for THAT site this TU no longer
// measures a minimal include set -- the ordering argument above now holds for the machine
// header only. It costs nothing: the site is `glm::abs`, which cannot bind an integer
// overload in any include set, and the radial case (moved by og-brawler-feature-separation task A24b
// to Attacks/Radial/RadialAbsQualificationTest.cpp) still pins the behaviour.
#include "OGBrawler/Attacks/Radial/RadialHitDetection.h"

// [og-attackstatetransition-cleanup task 8] The three DAttackCamera cases (formerly numbered 2, 3 and
// 4, DAttackAbs.Camera*) RETIRED with the PID camera they pinned: `dAttackCameraBehaviour::integrate`
// was replaced by a pure orbit camera, and none of the three sites survives. The new camera keeps
// `glm::abs` on every float, and its behaviour tests (DAttackOrbitCameraTest.cpp) drive leftward
// yaw and sub-1-degree steps, which a truncating integer overload would zero.

#include "catch_amalgamated.hpp"
#include "OGBrawler/Attacks/Radial/DAttackRadialSequence.h"
#include "OGBrawler/Attack/AttackId.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGSimulation/SimulationComposite.h"
#include "OGSimulation/SimulationDependencies.h"
#include "OGSimulation/PhysicsBodyAdapter.h"
#include "OGSimulation/SpatialQueryAdapter.h"
#include "OGSimulation/PhysicsBodyState.h"
#include "OGSimulation/QueryGeometry.h"
#include "OGSimulation/SpatialQueryResult.h"
#include "OGSimulation/SimulationFrame.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <cmath>
#include <vector>

// ---------------------------------------------------------------------------
// [movement-sim task 32] EVERY UNQUALIFIED FLOAT `abs(` IN og-brawler, PINNED.
//
// ⚠ THIS IS PORTABILITY HARDENING, NOT A BUG FIX. Every probe below was GREEN on
// the pre-fix tree: on this toolchain (MSVC 14.38) all five sites were ALREADY
// binding the float overload, exactly as task 29 measured for the guard site. No
// behaviour changed when they became `glm::abs`. Nothing here fixes a live defect.
//
// The exposure is OTHER toolchains. og-brawler targets a Godot port and a Jolt
// adapter, where the only `abs` visible at a header's point of definition may be
// C's `::abs(int)`. Under that overload a `float` argument is TRUNCATED on the way
// in and the result promoted back on the way out. `glm::abs` cannot resolve to an
// integer overload for a float argument, which is the whole reason for the change.
//
// A GREEN PROBE ALONE PROVES NOTHING, so each case below states the value the
// integer overload would produce, and each was run against a faithful mimic of that
// overload spliced into the real site — see impl/impl_notes_seam_32.md §3 for the
// RED output and the discriminating margins.
// ---------------------------------------------------------------------------

namespace dattackabstests
{

static constexpr float kDt  = 1.f / 60.f;
static constexpr float kEps = 1e-4f;

// ---------------------------------------------------------------------------
// Mocks. Deliberately local to this TU rather than shared with the task-29 guard
// file or the integrate3 file — both are held by other lanes, and a shared header
// would couple this file's fate to theirs.
// ---------------------------------------------------------------------------

struct MockPhysicsAdapter
{
    std::vector<glm::mat4> transforms;

    explicit MockPhysicsAdapter(std::size_t bodyCount)
        : transforms(bodyCount, glm::mat4(1.f))
    {}

    glm::mat4 getBodyTransform(BodyId id) const       { return transforms[id.value]; }
    void setBodyTransform(BodyId id, const glm::mat4& t) { transforms[id.value] = t; }

    void setBodyLinearVelocity(BodyId, const glm::vec3&)  {}
    void addBodyTorque(BodyId, const glm::vec3&)          {}
    void setBodyAngularVelocity(BodyId, const glm::vec3&) {}
    void addBodyAcceleration(BodyId, const glm::vec3&)    {}
    void addBodyVelocityChange(BodyId, const glm::vec3&)  {}
    glm::vec3 getBodyInertiaTensor(BodyId) const          { return glm::vec3(1.f); }
    PhysicsBodyState captureBodyState(BodyId) const       { return PhysicsBodyState{}; }
};

static_assert(PhysicsBodyAdapter<MockPhysicsAdapter>);

struct MockSpatialQueryAdapter
{
    SpatialQueryReport report;

    SpatialQueryReport overlap(const std::vector<QueryVolumeId>&) const { return report; }
    SweepHit sweep(QueryVolumeId, const glm::mat4&, const glm::vec3&) const { return SweepHit{}; }
    void setVolumeParentTransform(QueryVolumeId, const glm::mat4&) {}
    void enableShape(ShapeId)  {}
    void disableShape(ShapeId) {}
};

static_assert(SpatialQueryAdapter<MockSpatialQueryAdapter>);

// ===========================================================================
// MACHINE RIG — one dAttackMachineSimulation::integrate3 tick from Idle with the
// left attack held, which is the shortest path into the anonymous-namespace
// setRadialSimulationInitialConditions() where the :167 site lives. The site's
// only observable is the rotation axis it writes into the radial InitialConditions.
//
// [og-brawler-feature-separation task A1] This rig drove the legacy `integrate` until A1 deleted it
// (with `integrate2`). It drives `integrate3` now, on a flat ground sample and with no inbound hit,
// the same `brawlerGround::GroundSample{}` the legacy path passed. The stick is at rest, so
// `dAttackDirection::classify` picks the forward swing (4) where the legacy path picked 0 for a left
// press; the aim angle and the rotation axis it writes are bit-identical to the legacy path's for the
// three aims below (measured by A1), and the sequence id is read by no assertion here.
// ===========================================================================

static dAttackRadialSimulation::InitialConditions machineTick(const glm::vec3& aim)
{
    dAttackMachineSimulation::PlayerInputView pi{};
    pi.aimDirection = aim;
    pi.attackLeft   = true;

    MockPhysicsAdapter physics{ 2 };
    // integrate3 reads the chosen sequence's duration for the end tick, so the table must hold
    // ids 0..4. Each entry is the radial rig's one-segment sequence; only its duration is read.
    std::vector<DAttackRadialSequence> sequences;
    for (unsigned int i = 0; i < 5u; ++i)
    {
        sequences.emplace_back(
            std::vector<DAttackRadialSequencePoint>{
                { 0.0f, 0.0f, DAttackRadialSequenceState::Damaging },
                { 0.2f, 7.0f, DAttackRadialSequenceState::Idle } },
            0.1f,
            DAttackRadialSequence::turnAxis());
    }
    const brawlerProjectileSimulation::StaticData projectileStaticData(1.f, 1.f, 1.f, 1.f, 1.f);

    // [movement-sim task 84] The utils gained a currentTick, because integrate3 writes an
    // ABSOLUTE end tick on every radial edge. No assertion here reads that end tick, so any value
    // serves; 0 is the value the whole-brawler rigs in this suite start from.
    dAttackMachineSimulation::IntegrationUtils<MockPhysicsAdapter>
        utils{ kDt, 0u, sequences, physics, projectileStaticData };
    dAttackMachineSimulation::AllInput<MockPhysicsAdapter> allInput{ pi, utils };

    SimulationComposite<dAttackMachineSimulation::State, dAttackRadialSimulation::State,
        dAttackRadialSimulation::InitialConditions, brawlerProjectileSimulation::InitialConditions>
        composite(dAttackMachineSimulation::State{},     // Idle by default
            dAttackRadialSimulation::State{}, dAttackRadialSimulation::InitialConditions{},
            brawlerProjectileSimulation::InitialConditions{});
    SimulationComposite<brawlerGround::GroundSample, brawlerHitRouting::derivedState::InboundHit> derived(
        brawlerGround::GroundSample{}, brawlerHitRouting::derivedState::InboundHit{});
    auto deps = makeDependencies<dAttackMachineSimulation::Dependencies>(composite, derived);
    const simulatableBrawler::CharacterBindings bindings{ BodyId{ 1u } };

    dAttackMachineSimulation::integrate3(kDt, allInput, deps, bindings);

    REQUIRE(composite.get<dAttackMachineSimulation::State>().m_currentState == DAttackState::Attacking);
    return composite.get<dAttackRadialSimulation::InitialConditions>();
}

} // namespace dattackabstests

// ===========================================================================
// 5. DAttackMachineSimulation.h, setRadialSimulationInitialConditions — `abs(abs(aimDot) - 1.f) < 0.0001f`
//
// BYTE-IDENTICAL to the guard site task 29 fixed, and it feeds the same near-pole
// epsilon band: inside the band the initial aim rotation axis is forced to the fallback axis
// (0, -1, 0) (`aimFallbackAxis`, the chart-P turn axis, kept by og-sim-metres-yup task 26) instead
// of being derived from `cross(defaultForward, aim)`, which keeps `normalize` away from
// the zero vector. An integer overload collapses the expression to `|aimDot| == 1`
// EXACTLY and the band disappears.
//
// Fixture: aim 0.01 rad off forward, to the LEFT, so |aimDot| = cos(0.01) = 0.99995 and
// ||aimDot| - 1| = 5e-5 — inside the 1e-4 band with a factor of two to spare.
//   float overload: band live  -> axis = (0, -1, 0)      -> turnComponent = -1
//   int overload:   band dead  -> axis = normalize(cross(forward, aim)) = (0, +1, 0) -> turnComponent = +1
// Margin 2.0 against 1e-4.
//
// ⚠ NON-DISCRIMINATING BY CONSTRUCTION, so nobody adds one thinking it strengthens the
// case: a near-pole aim to the RIGHT gives (0, -1, 0) under BOTH overloads, because the cross
// product there already points along the fallback axis. Only an aim to the left separates them.
// ===========================================================================

TEST_CASE("DAttackAbs.MachineNearPoleAimTakesTheEpsilonBandBranch", "[DAttack][AbsQualification]")
{
    using namespace dattackabstests;

    const float theta = 0.01f;
    const float c = std::cos(theta);
    const float s = std::sin(theta);

    SECTION("0.01 rad off forward, to the LEFT — inside the band")
    {
        const auto ic = machineTick(glm::vec3(-s, 0.f, -c));
        INFO("turnComponent = " << simFrame::turnComponent(ic.initialAimRotationAxis)
             << " (float overload: -1, int overload: +1)");
        REQUIRE(simFrame::turnComponent(ic.initialAimRotationAxis) == Catch::Approx(-1.f).margin(kEps));
        REQUIRE(ic.initialAimAngle == Catch::Approx(theta).margin(1e-3f));
    }

    SECTION("POSITIVE CONTROL — a far-field aim derives a real axis under both overloads")
    {
        // 90 degrees off +X: ||aimDot| - 1| = 1, far outside the band either way, so the
        // axis comes from the cross product. A -X aim gives +Y (turnComponent +1 since
        // og-sim-metres-yup task 26); the arm exists to show the rig reads a genuine axis
        // rather than always reporting the fallback.
        const auto right = machineTick(glm::vec3(-1.f, 0.f, -0.f));
        REQUIRE(simFrame::turnComponent(right.initialAimRotationAxis) == Catch::Approx(1.f).margin(kEps));

        const auto left = machineTick(glm::vec3(1.f, 0.f, -0.f));
        REQUIRE(simFrame::turnComponent(left.initialAimRotationAxis) == Catch::Approx(-1.f).margin(kEps));
    }
}

#endif // WITH_LOW_LEVEL_TESTS
