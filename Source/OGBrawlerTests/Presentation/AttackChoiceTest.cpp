// SPDX-License-Identifier: BUSL-1.1
// docs/AttackChoiceTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/Attack/MoveMagnitude.h"
#include "OGBrawler/Attacks/Radial/DAttackDirectionClassifier.h"
#include "OGBrawler/Presentation/AttackChoice.h"
#include "OGBrawler/Presentation/SimTrigAcos.h"
#include "OGSimulation/SimTrig.h"

#include <glm/ext/scalar_constants.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace attackChoiceTests
{

using namespace brawlerPresentation;

glm::vec2 directionOf(double yawDeg, double length = 1.0)
{
    const double rad = yawDeg * 3.14159265358979323846 / 180.0;
    return glm::vec2(static_cast<float>(std::sin(rad) * length), static_cast<float>(std::cos(rad) * length));
}

int sequenceFor(double aimDeg, double moveDeg, double moveLength = 1.0)
{
    return swingSequenceFor(directionOf(aimDeg), directionOf(moveDeg, moveLength));
}

glm::vec3 simOf(const glm::vec2& authored)
{
    return glm::vec3(-authored.x, 0.f, -authored.y);
}

unsigned int classifierSequenceFor(const glm::vec2& aim, const glm::vec2& move)
{
    return dAttackDirection::classify(simOf(aim), simOf(move), move);
}

bool sameBits(float a, float b)
{
    return std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b) || (std::isnan(a) && std::isnan(b));
}

} // namespace attackChoiceTests

using namespace attackChoiceTests;

TEST_CASE("AttackChoice.StandingStillGivesTheForwardSwing", "[CharacterViz][AttackChoice]")
{
    CHECK(swingSequenceFor(glm::vec2(0.f, 1.f), glm::vec2(0.f, 0.f)) == kForwardSwingSequence);
    const float below = std::nextafter(kStandingStillMoveLength, 0.f);
    CHECK(swingSequenceFor(glm::vec2(0.f, 1.f), glm::vec2(-below, 0.f)) == kForwardSwingSequence);
    CHECK(swingSequenceFor(glm::vec2(0.f, 1.f), glm::vec2(-kStandingStillMoveLength, 0.f)) == kLeftSwingSequence);
    CHECK(swingSequenceFor(glm::vec2(0.f, 1.f), glm::vec2(-2.f * kStandingStillMoveLength, 0.f)) == kLeftSwingSequence);
    CHECK(swingSequenceFor(glm::vec2(0.f, 1.f), glm::vec2(2.f * kStandingStillMoveLength, 0.f)) == kRightSwingSequence);
}

TEST_CASE("AttackChoice.UnderThirtyDegreesFromTheAimIsTheForwardSwing", "[CharacterViz][AttackChoice]")
{
    for (const double aim : {0.0, 45.0, -120.0, 179.0})
    {
        INFO("aim at " << aim << " degrees");
        CHECK(sequenceFor(aim, aim) == kForwardSwingSequence);
        CHECK(sequenceFor(aim, aim + 29.9) == kForwardSwingSequence);
        CHECK(sequenceFor(aim, aim - 29.9) == kForwardSwingSequence);
        CHECK(sequenceFor(aim, aim + 30.1) != kForwardSwingSequence);
        CHECK(sequenceFor(aim, aim - 30.1) != kForwardSwingSequence);
    }
}

TEST_CASE("AttackChoice.WithinTenDegreesOfDeadBehindIsTheForwardSwing", "[CharacterViz][AttackChoice]")
{
    for (const double aim : {0.0, 45.0, -120.0, 179.0})
    {
        INFO("aim at " << aim << " degrees");
        CHECK(sequenceFor(aim, aim + 180.0) == kForwardSwingSequence);
        CHECK(sequenceFor(aim, aim + 170.1) == kForwardSwingSequence);
        CHECK(sequenceFor(aim, aim - 170.1) == kForwardSwingSequence);
        CHECK(sequenceFor(aim, aim + 169.9) != kForwardSwingSequence);
        CHECK(sequenceFor(aim, aim - 169.9) != kForwardSwingSequence);
    }
}

TEST_CASE("AttackChoice.AMoveToTheAimsRightGivesTheLeftSwing", "[CharacterViz][AttackChoice]")
{
    CHECK(swingSequenceFor(glm::vec2(0.f, 1.f), glm::vec2(-1.f, 0.f)) == kLeftSwingSequence);
    CHECK(swingSequenceFor(glm::vec2(0.f, 1.f), glm::vec2(1.f, 0.f)) == kRightSwingSequence);
    for (const double aim : {0.0, 45.0, 90.0, -120.0, 179.0})
        for (const double off : {31.0, 90.0, 169.0})
        {
            INFO("aim at " << aim << " degrees, move " << off << " degrees off it");
            CHECK(sequenceFor(aim, aim - off) == kLeftSwingSequence);
            CHECK(sequenceFor(aim, aim + off) == kRightSwingSequence);
        }
}

TEST_CASE("AttackChoice.TheAimsAndTheMovesLengthsAreIgnoredAboveStandingStill", "[CharacterViz][AttackChoice]")
{
    for (const double move : {0.0, 20.0, 45.0, 90.0, 175.0, -60.0, -150.0})
    {
        INFO("move at " << move << " degrees");
        const int unit = sequenceFor(0.0, move);
        CHECK(swingSequenceFor(directionOf(0.0, 3.7), directionOf(move)) == unit);
        CHECK(swingSequenceFor(directionOf(0.0, 0.01), directionOf(move, 0.25)) == unit);
    }
}

TEST_CASE("AttackChoice.EqualsTheSimulationsClassifier", "[CharacterViz][AttackChoice]")
{
    STATIC_REQUIRE(kStandingStillMoveLength == brawlerAttack::kMoveMagnitudeEpsilon);
    STATIC_REQUIRE(kForwardConeHalfAngleRad == dAttackDirection::kForwardConeHalfAngle);
    STATIC_REQUIRE(kBackpedalConeHalfAngleRad == dAttackDirection::kBackpedalConeHalfAngle);
    STATIC_REQUIRE(kForwardSwingSequence == dAttackDirection::kForwardSequenceId);
    STATIC_REQUIRE(kLeftSwingSequence == dAttackDirection::kLeftSequenceId);
    STATIC_REQUIRE(kRightSwingSequence == dAttackDirection::kRightSequenceId);
    STATIC_REQUIRE(simTrigPort::kHalfPi == simTrig::kHalfPi);

    std::size_t samples = 0;
    std::size_t mismatches = 0;
    std::array<std::size_t, 5> bySequence{};
    const auto compare = [&](const glm::vec2& aim, const glm::vec2& move)
    {
        const unsigned int classifier = classifierSequenceFor(aim, move);
        const std::uint8_t port = swingSequenceFor(aim, move);
        ++samples;
        if (classifier < bySequence.size())
            ++bySequence[classifier];
        if (port != classifier && ++mismatches <= 10)
        {
            INFO("aim (" << aim.x << ", " << aim.y << ") move (" << move.x << ", " << move.y << "): classifier " << classifier
                         << ", port " << int(port));
            CHECK(port == classifier);
        }
    };
    const float epsilon = brawlerAttack::kMoveMagnitudeEpsilon;
    for (int a = 0; a < 72; ++a)
    {
        const double aimDeg = a * 5.0;
        for (int m = 0; m < 72; ++m)
        {
            compare(directionOf(aimDeg, 3.7), directionOf(m * 5.0, 0.37));
            for (const float length : {std::nextafter(epsilon, 0.f), epsilon, std::nextafter(epsilon, 1.f)})
                compare(directionOf(aimDeg), directionOf(m * 5.0) * length);
        }
        for (const double edge : {30.0, -30.0, 170.0, -170.0, 180.0})
            for (const double offset : {0.0, 1e-3, -1e-3, 1e-5, -1e-5, 1e-6, -1e-6})
                compare(directionOf(aimDeg), directionOf(aimDeg + edge + offset));
    }
    INFO(samples << " samples");
    CHECK(samples == 72u * (72u * 4u + 35u));
    CHECK(mismatches == 0u);
    CHECK(bySequence[kRightSwingSequence] > 0u);
    CHECK(bySequence[kLeftSwingSequence] > 0u);
    CHECK(bySequence[kForwardSwingSequence] > 0u);

    std::size_t differing = 0;
    std::size_t values = 0;
    const float anchors[] = {-1.f, -0.5f, 0.f, 0.5f, 1.f, std::cos(dAttackDirection::kForwardConeHalfAngle),
        std::cos(glm::pi<float>() - dAttackDirection::kBackpedalConeHalfAngle)};
    for (const float anchor : anchors)
    {
        float below = anchor;
        float above = anchor;
        for (int ulp = 0; ulp < 2000; ++ulp, values += 2u)
        {
            differing += sameBits(simTrigPort::acos(below), simTrig::acos(below)) ? 0u : 1u;
            differing += sameBits(simTrigPort::acos(above), simTrig::acos(above)) ? 0u : 1u;
            below = std::nextafter(below, -2.f);
            above = std::nextafter(above, 2.f);
        }
    }
    for (int i = 0; i <= 20000; ++i, ++values)
    {
        const float value = -1.f + 2.f * static_cast<float>(i) / 20000.f;
        differing += sameBits(simTrigPort::acos(value), simTrig::acos(value)) ? 0u : 1u;
    }
    INFO(values << " acos values");
    CHECK(values == 7u * 4000u + 20001u);
    CHECK(differing == 0u);
}

#endif // WITH_LOW_LEVEL_TESTS
