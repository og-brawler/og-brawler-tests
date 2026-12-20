// SPDX-License-Identifier: BUSL-1.1
// docs/PresentedDirectionsTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/Presentation/AttackChoice.h"
#include "OGBrawler/Presentation/BrawlerPresentationInput.h"
#include "OGBrawler/Presentation/InputIntent.h"
#include "OGBrawler/Presentation/PresentedDirections.h"

#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <bit>
#include <cmath>
#include <cstdint>
#include <optional>

namespace presentedDirectionsTests
{

using namespace brawlerPresentation;

constexpr float kWalkSpeed = 300.f;
constexpr float kSimFacing = 37.f;
constexpr glm::vec2 kSimVelocity{-120.f, 45.f};

PresentedDirections presented(bool inputMayDrive, const std::optional<InputIntent>& intent)
{
    return presentedDirectionsOf(inputMayDrive, kSimFacing, kSimVelocity, intent, kWalkSpeed);
}

bool sameBits(float a, float b)
{
    return std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b);
}

bool sameBits(const PresentedDirections& a, const PresentedDirections& b)
{
    return sameBits(a.facingYawDeg, b.facingYawDeg) && sameBits(a.moveBody.x, b.moveBody.x)
        && sameBits(a.moveBody.y, b.moveBody.y) && a.previewSequence == b.previewSequence && a.fromInput == b.fromInput;
}

glm::vec3 worldOfBody(const glm::vec2& body, float facingYawDeg)
{
    const glm::quat yaw = glm::angleAxis(glm::radians(facingYawDeg), glm::vec3(0.f, 0.f, -1.f));
    return yaw * glm::vec3(body.x, body.y, 0.f);
}

bool nearVec3(const glm::vec3& a, const glm::vec3& b, float tolerance)
{
    return glm::length(a - b) <= tolerance;
}

} // namespace presentedDirectionsTests

using namespace presentedDirectionsTests;

TEST_CASE("PresentedDirections.WhenTheInputMayNotDriveTheIntentChangesNothing", "[CharacterViz][PresentedDirections]")
{
    for (const InputIntent intent : {InputIntent{{1.f, 0.f}, {0.f, -1.f}}, InputIntent{{0.f, 0.f}, {1.f, 0.f}}})
    {
        const PresentedDirections withIntent = presented(false, intent);
        CHECK(sameBits(withIntent, presented(false, std::nullopt)));
        CHECK(sameBits(withIntent.facingYawDeg, kSimFacing));
        CHECK_FALSE(withIntent.fromInput);
    }
    const PresentedDirections withoutIntent = presented(true, std::nullopt);
    CHECK(sameBits(withoutIntent, presented(false, std::nullopt)));
    CHECK_FALSE(withoutIntent.fromInput);
}

TEST_CASE("PresentedDirections.TheIntentSetsTheFacingTheMoveAndThePreview", "[CharacterViz][PresentedDirections]")
{
    const PresentedDirections walking = presented(true, InputIntent{{1.f, 0.f}, {0.f, -1.f}});
    CHECK(walking.fromInput);
    CHECK(walking.facingYawDeg == Catch::Approx(90.f).margin(1e-4));
    CHECK(nearVec3(glm::vec3(walking.moveBody, 0.f), glm::vec3(kWalkSpeed, 0.f, 0.f), 1e-3f));
    CHECK(walking.previewSequence == kRightSwingSequence);

    const PresentedDirections standing = presented(true, InputIntent{{0.f, -1.f}, {0.f, 0.f}});
    CHECK(standing.fromInput);
    CHECK(standing.facingYawDeg == Catch::Approx(180.f).margin(1e-4));
    CHECK(standing.moveBody == glm::vec2(0.f, 0.f));
    CHECK(standing.previewSequence == kForwardSwingSequence);

    const PresentedDirections inside = presented(true, InputIntent{{0.f, 1.f}, {0.f, 0.1f}});
    CHECK(inside.moveBody.y == Catch::Approx(0.1f * kWalkSpeed));
}

TEST_CASE("PresentedDirections.AnAimOfZeroKeepsTheSimsFacing", "[CharacterViz][PresentedDirections]")
{
    for (const float zero : {0.f, -0.f})
    {
        const PresentedDirections result = presented(true, InputIntent{{zero, zero}, {0.f, 1.f}});
        CHECK(result.fromInput);
        CHECK(sameBits(result.facingYawDeg, kSimFacing));
        CHECK(nearVec3(worldOfBody(result.moveBody, result.facingYawDeg), glm::vec3(0.f, kWalkSpeed, 0.f), 1e-3f));
        CHECK(result.previewSequence == swingSequenceFor(directionOfYaw(kSimFacing), glm::vec2(0.f, 1.f)));
        CHECK(result.previewSequence == kLeftSwingSequence);
    }
    const PresentedDirections tiny = presented(true, InputIntent{{1e-20f, 0.f}, {0.f, 0.f}});
    CHECK(tiny.facingYawDeg == Catch::Approx(90.f).margin(1e-4));
}

TEST_CASE("PresentedDirections.TheMoveIsClampedToWalkSpeedAndTurnedIntoTheFacing", "[CharacterViz][PresentedDirections]")
{
    for (const float aimDeg : {0.f, 90.f, -45.f, 150.f})
        for (const float moveDeg : {0.f, 30.f, 120.f, -100.f})
        {
            INFO("aim " << aimDeg << ", move " << moveDeg);
            const glm::vec2 aim = directionOfYaw(aimDeg);
            const glm::vec2 move = directionOfYaw(moveDeg) * 2.5f;
            const PresentedDirections result = presented(true, InputIntent{aim, move});
            CHECK(glm::length(result.moveBody) == Catch::Approx(kWalkSpeed));
            CHECK(nearVec3(worldOfBody(result.moveBody, result.facingYawDeg), glm::vec3(directionOfYaw(moveDeg) * kWalkSpeed, 0.f),
                1e-2f));
        }
    const PresentedDirections fromSim = presented(false, std::nullopt);
    CHECK(nearVec3(worldOfBody(fromSim.moveBody, kSimFacing), glm::vec3(kSimVelocity, 0.f), 1e-3f));
}

TEST_CASE("PresentedDirections.APositiveYawTurnsForwardTowardPlusX", "[CharacterViz][PresentedDirections]")
{
    CHECK(yawDegOf(glm::vec2(0.f, 1.f)) == 0.f);
    CHECK(yawDegOf(glm::vec2(1.f, 0.f)) == Catch::Approx(90.f).margin(1e-4));
    CHECK(yawDegOf(glm::vec2(-1.f, 0.f)) == Catch::Approx(-90.f).margin(1e-4));
    CHECK(yawDegOf(glm::vec2(0.f, -1.f)) == Catch::Approx(180.f).margin(1e-4));
    for (const float aimDeg : {0.f, 30.f, 90.f, 135.f, -60.f, -179.f})
    {
        INFO("aim " << aimDeg);
        const glm::vec2 aim = directionOfYaw(aimDeg) * 4.f;
        const float yaw = presented(true, InputIntent{aim, {0.f, 0.f}}).facingYawDeg;
        CHECK(nearVec3(worldOfBody(glm::vec2(0.f, 1.f), yaw), glm::vec3(glm::normalize(aim), 0.f), 1e-5f));
        CHECK(nearVec3(glm::vec3(directionOfYaw(yaw), 0.f), glm::vec3(glm::normalize(aim), 0.f), 1e-5f));
    }
}

TEST_CASE("PresentedDirections.ThePreviewIsTheSwingAPressWouldStartNow", "[CharacterViz][PresentedDirections]")
{
    CHECK(presented(true, InputIntent{{0.f, 1.f}, {-1.f, 0.f}}).previewSequence == kLeftSwingSequence);
    CHECK(presented(true, InputIntent{{0.f, 1.f}, {1.f, 0.f}}).previewSequence == kRightSwingSequence);
    CHECK(presented(true, InputIntent{{0.f, 1.f}, {0.f, 0.f}}).previewSequence == kForwardSwingSequence);
    CHECK(presented(true, InputIntent{{0.f, 1.f}, {0.f, -1.f}}).previewSequence == kForwardSwingSequence);
    CHECK(presented(true, InputIntent{{0.f, 1.f}, {-0.05f, 0.f}}).previewSequence == kLeftSwingSequence);

    const auto fromSim = [](float facingDeg, glm::vec2 velocity)
    { return presentedDirectionsOf(false, facingDeg, velocity, std::nullopt, kWalkSpeed).previewSequence; };
    CHECK(fromSim(0.f, glm::vec2(-200.f, 0.f)) == kLeftSwingSequence);
    CHECK(fromSim(0.f, glm::vec2(200.f, 0.f)) == kRightSwingSequence);
    CHECK(fromSim(0.f, glm::vec2(0.f, 0.f)) == kForwardSwingSequence);
    CHECK(fromSim(90.f, glm::vec2(0.f, 200.f)) == kLeftSwingSequence);
    CHECK(fromSim(90.f, glm::vec2(0.f, -200.f)) == kRightSwingSequence);
}

TEST_CASE("PresentedDirections.TheRecordOverloadReadsTheRecordsFacingVelocityAndIntent", "[CharacterViz][PresentedDirections]")
{
    PresentationInput input;
    input.simFacingWorld = directionOfYaw(kSimFacing);
    input.planarVelocityWorld = kSimVelocity;
    const float recordFacing = yawDegOf(input.simFacingWorld);
    CHECK(recordFacing == Catch::Approx(kSimFacing).margin(1e-4));
    CHECK(sameBits(presentedDirectionsOf(input, true, kWalkSpeed),
        presentedDirectionsOf(true, recordFacing, kSimVelocity, std::nullopt, kWalkSpeed)));
    input.intent = InputIntent{{1.f, 0.f}, {0.f, -1.f}};
    CHECK(sameBits(presentedDirectionsOf(input, true, kWalkSpeed),
        presentedDirectionsOf(true, recordFacing, kSimVelocity, input.intent, kWalkSpeed)));
    CHECK(presentedDirectionsOf(input, true, kWalkSpeed).fromInput);
    CHECK_FALSE(presentedDirectionsOf(input, false, kWalkSpeed).fromInput);
}

#endif // WITH_LOW_LEVEL_TESTS
