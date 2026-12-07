// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

#include "OGBrawler/Guard/GuardSeam.h"
#include "OGBrawler/Guard/HoldGuard.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attacks/Radial/DAttackVisualizationUtils.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/Attack/DAttackSequenceId.h"
#include "OGBrawler/BrawlerSyncedPlayerInput.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "catch_amalgamated.hpp"

#include "glm/common.hpp"
#include "glm/geometric.hpp"
#include "glm/gtc/constants.hpp"
#include "glm/gtc/matrix_transform.hpp"
#include "glm/gtc/quaternion.hpp"
#include "glm/mat4x4.hpp"
#include "glm/vec3.hpp"

#include "OGSimulation/BodyId.h"
#include "OGSimulation/SimTrig.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SurfaceFrame.h"

namespace guardSeamTests
{
    using brawlerGuard::GuardOutcome;
    using brawlerGuard::GuardPose;
    using brawlerGuard::Missile;
    using brawlerGuard::Swing;
    using brawlerGuard::SwingLane;

    template <typename T>
    bool sameBits(const T& a, const T& b)
    {
        return std::memcmp(&a, &b, sizeof(T)) == 0;
    }

    GuardPose identityGuard()
    {
        const glm::mat4 transform(1.f);
        return GuardPose{ transform, surfaceFrame::surfaceUpOf(transform) };
    }

    float swingTd(const glm::vec3& attackerRoot, float& side)
    {
        const GuardPose guard = identityGuard();
        const glm::vec3 guardForward = simFrame::forwardColumn(guard.transform);
        glm::vec3 direction = attackerRoot;
        direction -= guard.up * glm::dot(direction, guard.up);
        const glm::vec3 n = glm::normalize(direction);
        side = glm::dot(glm::cross(n, guardForward), guard.up);
        return simTrig::acos(glm::clamp(glm::dot(n, guardForward), -1.f, 1.f));
    }

    float missileAngle(const glm::vec3& spawnDir)
    {
        const GuardPose guard = identityGuard();
        glm::vec3 guardForward = simFrame::forwardColumn(guard.transform);
        guardForward /= glm::length(guardForward);
        glm::vec3 incoming = -spawnDir;
        incoming -= guard.up * glm::dot(incoming, guard.up);
        incoming = glm::normalize(incoming);
        return simTrig::acos(glm::clamp(glm::dot(guardForward, incoming), -1.f, 1.f));
    }

    bool swingBlocked(SwingLane lane, const glm::vec3& attackerRoot)
    {
        return brawlerGuard::respond(identityGuard(), Swing{ attackerRoot, glm::vec3(0.f), lane }) == GuardOutcome::Blocked;
    }

    bool missileBlocked(const glm::vec3& spawnDir)
    {
        return brawlerGuard::respond(identityGuard(), Missile{ spawnDir }) == GuardOutcome::Blocked;
    }

    const glm::vec3 kAtMiddleOnTheRight(0.247403368f, 0.f, -0.96890825f);
    const glm::vec3 kAtMiddleOnTheLeft(-0.247403368f, 0.f, -0.96890825f);
    const glm::vec3 kAtOuterOnTheRight(1.f, 0.f, 0.f);
    const glm::vec3 kAtOuterOnTheLeft(-1.f, 0.f, 0.f);
    const glm::vec3 kInsideOuterOnTheRight(1.f, 0.f, -0.001f);
    const glm::vec3 kInsideOuterOnTheLeft(-1.f, 0.f, -0.001f);
    const glm::vec3 kStraightAhead(0.f, 0.f, -1.f);

    struct PoseReader
    {
        glm::mat4 transform{ 1.f };
        mutable BodyId lastAsked{ 0 };
        glm::mat4 getBodyTransform(BodyId id) const
        {
            lastAsked = id;
            return transform;
        }
    };
}

using namespace guardSeamTests;

TEST_CASE("GuardSeam.ArcAndRingBitsArePinned", "[DAttack]")
{
    const brawlerGuard::GuardArcs arcs = brawlerGuard::arcsOf();
    CHECK(std::bit_cast<std::uint32_t>(arcs.middle) == 0x3E800000u);
    CHECK(std::bit_cast<std::uint32_t>(arcs.outer) == 0x3FC90FDBu);
    CHECK(std::bit_cast<std::uint32_t>(arcs.outer) == std::bit_cast<std::uint32_t>(static_cast<float>(glm::pi<float>() * 0.5)));
    CHECK(std::bit_cast<std::uint32_t>(brawlerGuard::ringRadiusOf()) == 0x3F666666u);
}

TEST_CASE("GuardSeam.TheRadialLaneMapIsTodaysSequenceTest", "[DAttack]")
{
    CHECK(dAttackRadialSimulation::swingLaneOf(4u) == SwingLane::Centre);
    CHECK(dAttackRadialSimulation::swingLaneOf(0u) == SwingLane::FromLeft);
    CHECK(dAttackRadialSimulation::swingLaneOf(2u) == SwingLane::FromLeft);
    CHECK(dAttackRadialSimulation::swingLaneOf(1u) == SwingLane::FromRight);
    CHECK(dAttackRadialSimulation::swingLaneOf(3u) == SwingLane::FromRight);
    for (const unsigned int id : { 5u, 6u, 7u, 31u, 1000u, kHadoukenSequenceSentinel, InvalidAttackSequenceId })
        CHECK(dAttackRadialSimulation::swingLaneOf(id) == SwingLane::Unblockable);
}

TEST_CASE("GuardSeam.EachLaneAtTheMiddleArcBoundary", "[DAttack]")
{
    float side = 0.f;
    REQUIRE(swingTd(kAtMiddleOnTheRight, side) == brawlerGuard::arcsOf().middle);
    REQUIRE(side > 0.f);
    REQUIRE(swingTd(kAtMiddleOnTheLeft, side) == brawlerGuard::arcsOf().middle);
    REQUIRE(side < 0.f);
    REQUIRE(swingTd(kStraightAhead, side) < brawlerGuard::arcsOf().middle);

    CHECK(swingBlocked(SwingLane::Centre, kStraightAhead));
    CHECK_FALSE(swingBlocked(SwingLane::Centre, kAtMiddleOnTheRight));
    CHECK_FALSE(swingBlocked(SwingLane::Centre, kAtMiddleOnTheLeft));

    CHECK(swingBlocked(SwingLane::FromRight, kAtMiddleOnTheRight));
    CHECK_FALSE(swingBlocked(SwingLane::FromRight, kAtMiddleOnTheLeft));
    CHECK_FALSE(swingBlocked(SwingLane::FromRight, kStraightAhead));

    CHECK(swingBlocked(SwingLane::FromLeft, kAtMiddleOnTheLeft));
    CHECK_FALSE(swingBlocked(SwingLane::FromLeft, kAtMiddleOnTheRight));
    CHECK_FALSE(swingBlocked(SwingLane::FromLeft, kStraightAhead));

    CHECK_FALSE(swingBlocked(SwingLane::Unblockable, kStraightAhead));
    CHECK_FALSE(swingBlocked(SwingLane::Unblockable, kAtMiddleOnTheRight));
    CHECK_FALSE(swingBlocked(SwingLane::Unblockable, kAtMiddleOnTheLeft));
}

TEST_CASE("GuardSeam.EachLaneAtTheOuterArcBoundary", "[DAttack]")
{
    float side = 0.f;
    REQUIRE(swingTd(kAtOuterOnTheRight, side) == brawlerGuard::arcsOf().outer);
    REQUIRE(side > 0.f);
    REQUIRE(swingTd(kAtOuterOnTheLeft, side) == brawlerGuard::arcsOf().outer);
    REQUIRE(side < 0.f);
    const float insideRight = swingTd(kInsideOuterOnTheRight, side);
    REQUIRE(insideRight < brawlerGuard::arcsOf().outer);
    REQUIRE(insideRight > brawlerGuard::arcsOf().middle);
    REQUIRE(side > 0.f);
    REQUIRE(swingTd(kInsideOuterOnTheLeft, side) < brawlerGuard::arcsOf().outer);
    REQUIRE(side < 0.f);

    for (const SwingLane lane : { SwingLane::Centre, SwingLane::FromLeft, SwingLane::FromRight, SwingLane::Unblockable })
    {
        CHECK_FALSE(swingBlocked(lane, kAtOuterOnTheRight));
        CHECK_FALSE(swingBlocked(lane, kAtOuterOnTheLeft));
    }
    CHECK(swingBlocked(SwingLane::FromRight, kInsideOuterOnTheRight));
    CHECK(swingBlocked(SwingLane::FromLeft, kInsideOuterOnTheLeft));
    CHECK_FALSE(swingBlocked(SwingLane::FromRight, kInsideOuterOnTheLeft));
    CHECK_FALSE(swingBlocked(SwingLane::FromLeft, kInsideOuterOnTheRight));
    CHECK_FALSE(swingBlocked(SwingLane::Centre, kInsideOuterOnTheRight));
    CHECK_FALSE(swingBlocked(SwingLane::Unblockable, kInsideOuterOnTheRight));
}

TEST_CASE("GuardSeam.TheMissileAtBothArcBoundaries", "[DAttack]")
{
    const glm::vec3 atMiddle = -kAtMiddleOnTheRight;
    const glm::vec3 pastMiddle(-0.2475f, 0.f, 0.96890825f);
    const glm::vec3 insideMiddle(-0.2473f, 0.f, 0.96890825f);
    const glm::vec3 atOuter = -kAtOuterOnTheRight;
    const glm::vec3 insideOuter = -kInsideOuterOnTheRight;
    REQUIRE(missileAngle(atMiddle) == brawlerGuard::arcsOf().middle);
    REQUIRE(missileAngle(-kAtMiddleOnTheLeft) == brawlerGuard::arcsOf().middle);
    REQUIRE(missileAngle(pastMiddle) > brawlerGuard::arcsOf().middle);
    REQUIRE(missileAngle(insideMiddle) < brawlerGuard::arcsOf().middle);
    REQUIRE(missileAngle(atOuter) == brawlerGuard::arcsOf().outer);
    REQUIRE(missileAngle(insideOuter) < brawlerGuard::arcsOf().outer);

    CHECK(missileBlocked(-kStraightAhead));
    CHECK(missileBlocked(insideMiddle));
    CHECK(missileBlocked(atMiddle));
    CHECK(missileBlocked(-kAtMiddleOnTheLeft));
    CHECK_FALSE(missileBlocked(pastMiddle));
    CHECK_FALSE(missileBlocked(insideOuter));
    CHECK_FALSE(missileBlocked(atOuter));
}

TEST_CASE("GuardSeam.SequenceIdsAboveFourAreNeverBlocked", "[DAttack]")
{
    int controlBlocks = 0;
    int unblockableBlocks = 0;
    int probes = 0;
    for (int step = 0; step < 720; ++step)
    {
        const float heading = glm::two_pi<float>() * static_cast<float>(step) / 720.f;
        const glm::vec3 attacker(std::sin(heading), 0.f, -std::cos(heading));
        for (const unsigned int id : { 0u, 1u, 4u })
            controlBlocks += swingBlocked(dAttackRadialSimulation::swingLaneOf(id), attacker) ? 1 : 0;
        for (const unsigned int id : { 5u, 6u, 7u, 31u, 1000u, kHadoukenSequenceSentinel, InvalidAttackSequenceId })
        {
            ++probes;
            unblockableBlocks += swingBlocked(dAttackRadialSimulation::swingLaneOf(id), attacker) ? 1 : 0;
        }
    }
    for (const glm::vec3& attacker : { kAtMiddleOnTheRight, kAtMiddleOnTheLeft, kInsideOuterOnTheRight, kInsideOuterOnTheLeft, kStraightAhead })
    {
        for (const unsigned int id : { 5u, 6u, 7u, 31u, 1000u, kHadoukenSequenceSentinel, InvalidAttackSequenceId })
        {
            ++probes;
            unblockableBlocks += swingBlocked(dAttackRadialSimulation::swingLaneOf(id), attacker) ? 1 : 0;
        }
    }
    std::printf("[GuardSeam.idsAboveFour] probes=%d unblockableBlocks=%d controlBlocks=%d\n", probes, unblockableBlocks, controlBlocks);
    CHECK(controlBlocks > 0);
    CHECK(unblockableBlocks == 0);
}

TEST_CASE("GuardSeam.RaisedIsTheMachineIdle", "[DAttack]")
{
    CHECK(brawlerGuard::raised(DAttackState::Idle));
    CHECK_FALSE(brawlerGuard::raised(DAttackState::Attacking));
    CHECK_FALSE(brawlerGuard::raised(DAttackState::GuardFlinch));
    CHECK_FALSE(brawlerGuard::raised(DAttackState::HitFlinch));
}

TEST_CASE("GuardSeam.RootsCharacterIsTheHoldGuardBit", "[DAttack]")
{
    simulatableBrawler::SyncedPlayerInput input{};
    CHECK_FALSE(brawlerGuard::rootsCharacter(input));
    input.flags = brawlerMovementSimulation::kInputFlagHoldGuard;
    CHECK(brawlerGuard::rootsCharacter(input));
    input.flags = static_cast<std::uint8_t>(0xFFu & ~brawlerMovementSimulation::kInputFlagHoldGuard);
    CHECK_FALSE(brawlerGuard::rootsCharacter(input));
}

TEST_CASE("GuardSeam.PoseOfIsTheReadersTransform", "[DAttack]")
{
    PoseReader reader;
    reader.transform = glm::rotate(glm::mat4(1.f), 0.7f, glm::normalize(glm::vec3(0.2f, 1.f, -0.3f)));
    reader.transform[3] = glm::vec4(1.5f, -0.25f, 3.f, 1.f);
    const GuardPose pose = brawlerGuard::poseOf(BodyId{ 9 }, reader);
    CHECK(reader.lastAsked == BodyId{ 9 });
    CHECK(sameBits(pose.transform, reader.transform));
    const glm::vec3 up = surfaceFrame::surfaceUpOf(reader.transform);
    CHECK(sameBits(pose.up, up));
}

TEST_CASE("GuardSeam.VizPoseOfIsTheGuardStatesTransform", "[DAttack]")
{
    dAttackGuardSimulation::State state;
    state.bodyState.position = glm::vec3(-2.f, 0.4f, 7.25f);
    state.bodyState.rotation = glm::angleAxis(0.3f, glm::normalize(glm::vec3(0.1f, 1.f, 0.2f)));
    const glm::mat4 expected = glm::translate(glm::mat4(1.f), state.bodyState.position)
                             * glm::mat4_cast(state.bodyState.rotation);
    const GuardPose pose = brawlerGuard::vizPoseOf(state);
    CHECK(sameBits(pose.transform, expected));
    const glm::vec3 up = surfaceFrame::surfaceUpOf(expected);
    CHECK(sameBits(pose.up, up));
    const glm::vec3 bodyUp = dAttackVisualizationUtils::guardBodyUp(state);
    CHECK(sameBits(bodyUp, up));
}

#endif // WITH_LOW_LEVEL_TESTS
