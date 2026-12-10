// SPDX-License-Identifier: BUSL-1.1
// docs/AttackStateTransitionTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/InputSequence/GameMotions.h"
#include "OGBrawler/Attack/MoveMagnitude.h"
#include "OGSimulation/SimulationFrame.h"

#include <cmath>

namespace attackTransitionTests
{

inline float degrees(float d)
{
    return d * inputSequence::pi / 180.f;
}

inline glm::vec3 stickAt(const glm::vec3& aim, float aimRelativeAngle)
{
    const glm::vec3 forward = glm::normalize(simFrame::flatten(aim));
    const glm::vec3 right = simFrame::fromForwardRight(
        glm::vec2(simFrame::forwardRight(forward).y, -simFrame::forwardRight(forward).x), 0.f);
    return std::cos(aimRelativeAngle) * forward + std::sin(aimRelativeAngle) * right;
}

} // namespace attackTransitionTests

TEST_CASE("DAttack.AttackTransitions.StickMatchesStepAtTheBoundaries", "[DAttack][AttackTransitions]")
{
    using namespace attackTransitionTests;
    using inputSequence::stickMatchesStep;

    const glm::vec3 aim = glm::vec3(0.f, 0.f, -1.f);
    const float tolerance = kBackShortcutStep.angleTolerance;
    const float margin = degrees(0.1f);
    constexpr float kDeadzone = 0.2f;

    for (const float sign : { 1.f, -1.f })
    {
        INFO("side " << sign);
        CHECK(stickMatchesStep(stickAt(aim, inputSequence::angle::Back + sign * (tolerance - margin)),
                               aim, kBackShortcutStep, kDeadzone));
        CHECK_FALSE(stickMatchesStep(stickAt(aim, inputSequence::angle::Back + sign * (tolerance + margin)),
                                     aim, kBackShortcutStep, kDeadzone));
    }

    const glm::vec3 deadBack = stickAt(aim, inputSequence::angle::Back);
    CHECK(stickMatchesStep(deadBack, aim, kBackShortcutStep, kDeadzone));
    CHECK_FALSE(stickMatchesStep(deadBack * 0.1f, aim, kBackShortcutStep, kDeadzone));
    CHECK(stickMatchesStep(deadBack * 0.1f, aim, kBackShortcutStep, 0.05f));
    CHECK_FALSE(stickMatchesStep(glm::vec3(0.f), aim, kBackShortcutStep, dAttackDirection::kMoveMagnitudeEpsilon));
    CHECK(stickMatchesStep(deadBack, glm::normalize(glm::vec3(0.f, -1.f, -1.f)), kBackShortcutStep, kDeadzone));
    CHECK(stickMatchesStep(deadBack + glm::vec3(0.f, 5.f, -0.f), aim, kBackShortcutStep, kDeadzone));
    CHECK_FALSE(stickMatchesStep(deadBack, glm::vec3(0.f, 1.f, -0.f), kBackShortcutStep, kDeadzone));
}

#endif
