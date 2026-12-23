// SPDX-License-Identifier: BUSL-1.1
// docs/GroundChangeTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/BrawlerGroundFrame.h"
#include "OGBrawler/Movement/GroundSampleSubSimulation.h"
#include "OGBrawler/Presentation/BrawlerPresentation.h"

#if __has_include("OGSimulationJolt/JoltWorld.h")
#include "../GoldenTrace/GoldenTraceScenario.h"
#include "../GoldenTrace/GoldenTraceScene.h"
#define OG_GROUND_CHANGE_TEST_HAS_JOLT 1
#else
#define OG_GROUND_CHANGE_TEST_HAS_JOLT 0
#endif

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace groundChangeTests
{
namespace
{

glm::vec3 slopeNormal(float degrees)
{
    const float angle = glm::radians(degrees);
    return glm::vec3(0.f, std::cos(angle), std::sin(angle));
}

} // namespace
} // namespace groundChangeTests

TEST_CASE("GroundChange.TheLastTwoAreKeptAndAResimulatedTickTakesItsOwnBack", "[CharacterViz][GroundChange]")
{
    using brawlerGround::GroundSample;
    using brawlerGround::NormalChange;
    using brawlerGround::withChangesSince;
    const brawlerMovementSimulation::StaticData sd = simulatableBrawler::StaticData{}.m_movementStaticData;
    const glm::vec3 slope = groundChangeTests::slopeNormal(20.f);
    const glm::vec3 steep = groundChangeTests::slopeNormal(30.f);
    const glm::vec3 root(0.f, 1.06f, 0.f);
    const GroundSample onLevel{simFrame::kUp, glm::vec3(0.f)};
    const GroundSample onSlope{slope, glm::vec3(0.1f, 0.f, 0.f)};
    const GroundSample onSteep{steep, glm::vec3(0.2f, 0.f, 0.f)};
    const auto is = [](const std::optional<NormalChange>& change, std::uint32_t tick, const glm::vec3& before)
    { return change.has_value() && change->tick == tick && change->normalBefore == before; };

    const GroundSample level = withChangesSince(GroundSample{}, onLevel, root, sd, 10u);
    CHECK_FALSE(level.lastChange.has_value());
    CHECK(level.contactPoint == onLevel.contactPoint);
    CHECK_FALSE(withChangesSince(level, GroundSample{groundChangeTests::slopeNormal(0.05f), glm::vec3(0.f)}, root, sd, 11u).lastChange.has_value());

    const GroundSample first = withChangesSince(level, onSlope, root, sd, 20u);
    CHECK(first.normal == slope);
    REQUIRE(is(first.lastChange, 20u, simFrame::kUp));
    CHECK(first.lastChange->rootHeightBefore == 1.06f);
    CHECK(first.lastChange->contactPointBefore == onLevel.contactPoint);
    CHECK_FALSE(first.changeBeforeLast.has_value());

    const GroundSample kept = withChangesSince(first, onSlope, root, sd, 21u);
    CHECK(is(kept.lastChange, 20u, simFrame::kUp));

    const GroundSample second = withChangesSince(kept, onSteep, glm::vec3(0.f, 1.1f, 0.f), sd, 25u);
    REQUIRE(is(second.lastChange, 25u, slope));
    CHECK(std::abs(second.lastChange->rootHeightBefore.value_or(0.f) - 1.1f) < 1e-6f);
    CHECK(second.lastChange->contactPointBefore == onSlope.contactPoint);
    CHECK(is(second.changeBeforeLast, 20u, simFrame::kUp));

    const GroundSample third = withChangesSince(second, onLevel, root, sd, 30u);
    CHECK(is(third.lastChange, 30u, steep));
    CHECK(is(third.changeBeforeLast, 25u, slope));

    const GroundSample again = withChangesSince(second, onSteep, root, sd, 25u);
    CHECK(is(again.lastChange, 25u, slope));
    CHECK(again.lastChange->rootHeightBefore == second.lastChange->rootHeightBefore);
    CHECK(again.lastChange->contactPointBefore == onSlope.contactPoint);
    CHECK(is(again.changeBeforeLast, 20u, simFrame::kUp));
    const GroundSample neverHappened = withChangesSince(first, onLevel, root, sd, 20u);
    CHECK_FALSE(neverHappened.lastChange.has_value());
    const GroundSample beforeBoth = withChangesSince(second, onLevel, root, sd, 19u);
    CHECK_FALSE(beforeBoth.lastChange.has_value());
    CHECK_FALSE(beforeBoth.changeBeforeLast.has_value());

    const GroundSample landed = withChangesSince(GroundSample{}, onSlope, root, sd, 40u);
    REQUIRE(is(landed.lastChange, 40u, simFrame::kUp));
    CHECK_FALSE(landed.lastChange->rootHeightBefore.has_value());
    CHECK_FALSE(landed.lastChange->contactPointBefore.has_value());

    for (const float teleportedTo : {2.6f, -0.5f})
    {
        const GroundSample teleported = withChangesSince(first, GroundSample{}, glm::vec3(0.f, teleportedTo, 0.f), sd, 21u);
        REQUIRE(is(teleported.lastChange, 21u, slope));
        CHECK_FALSE(teleported.lastChange->rootHeightBefore.has_value());
        CHECK_FALSE(teleported.lastChange->contactPointBefore.has_value());
    }

    const float probeRadius = sd.capsuleRadius - brawlerMovementSimulation::kProbeShrink;
    for (const float degrees : {0.f, 20.f, 40.f})
    {
        INFO(degrees << " degrees");
        const glm::vec3 face = groundChangeTests::slopeNormal(degrees);
        const float highestSupported = sd.capsuleHalfHeight + sd.rideHeight + sd.snapDistance + probeRadius * (1.f / face.y - 1.f);
        const auto leftFrom = [&](float height)
        {
            return withChangesSince(GroundSample{face, glm::vec3(0.f)}, GroundSample{groundChangeTests::slopeNormal(-30.f), glm::vec3(0.f)},
                glm::vec3(0.f, height, 0.f), sd, 50u);
        };
        CHECK(leftFrom(highestSupported - 0.001f).lastChange->rootHeightBefore.has_value());
        CHECK_FALSE(leftFrom(highestSupported + 0.01f).lastChange->rootHeightBefore.has_value());
    }
}

#if OG_GROUND_CHANGE_TEST_HAS_JOLT

namespace groundChangeTests
{
namespace
{

using brawlerPresentation::GroundChange;
using brawlerPresentation::PresentationInput;

constexpr unsigned int kWalker = 1u;
constexpr std::uint32_t kWalkTick = 40u;
constexpr std::uint32_t kLiftTick = 190u;
constexpr std::uint32_t kSecondLiftTick = 250u;
constexpr std::uint32_t kLastTick = 310u;
constexpr std::int32_t kLateInput = -6;
constexpr std::int32_t kEarlyInput = 6;
constexpr float kRampDegrees = 20.f;
constexpr float kRampLength = 1.f;
constexpr glm::vec3 kSpawn{0.f, 1.06f, 0.5f};

struct RampScenario
{
    static constexpr const char* kGenerator = "GroundChange";
    static constexpr float kDtSeconds = 1.f / 60.f;
    static constexpr std::uint32_t kScenarioTicks = kLastTick;
    static constexpr goldenTraceScene::Character kCharacters[] = {{kWalker, 0u, "A.", kSpawn}};
    static constexpr goldenTraceScene::SpawnPoint kSpawns[] = {{0u, kSpawn}};
    static constexpr goldenTraceScene::Teleport kTeleports[] = {{kWalker, kLiftTick, {0.f, 2.6f, -0.45f}}, {kWalker, kSecondLiftTick, {0.f, 2.6f, -0.45f}}};
    static inline std::int32_t inputShiftTicks = 0;

    static bool isSampleTick(std::uint32_t) { return false; }
    static StaticWorldDescription statics()
    {
        constexpr float kHalf = 0.5f;
        const float angle = glm::radians(kRampDegrees);
        const glm::vec3 uphill(0.f, std::sin(angle), -std::cos(angle));
        const glm::quat level(1.f, 0.f, 0.f, 0.f);
        const glm::vec3 crest = uphill * kRampLength;
        StaticWorldDescription description;
        description.shapes.push_back(goldenTraceScenario::staticBox({0.f, -kHalf, 5.f}, level, {5.f, kHalf, 5.f}, 1u));
        description.shapes.push_back(goldenTraceScenario::staticBox(crest * 0.5f - slopeNormal(kRampDegrees) * kHalf,
            glm::quat(std::cos(angle * 0.5f), std::sin(angle * 0.5f), 0.f, 0.f), {5.f, kHalf, kRampLength * 0.5f}, 2u));
        description.shapes.push_back(goldenTraceScenario::staticBox({0.f, crest.y - kHalf, crest.z - 5.f}, level, {5.f, kHalf, 5.f}, 3u));
        return description;
    }
    static simulatableBrawler::StaticData staticData(float gravityScale) { return goldenTraceScenario::scenarioStaticData(gravityScale); }
    static simulatableBrawler::PlayerInput inputAt(unsigned int, std::uint32_t tick)
    {
        simulatableBrawler::PlayerInput input = simulatableBrawler::getZeroPlayerInput();
        const std::int32_t seen = static_cast<std::int32_t>(tick) + inputShiftTicks;
        input.aimDirection = simFrame::kForward;
        input.moveDirectionWorld = seen >= static_cast<std::int32_t>(kWalkTick) && seen < static_cast<std::int32_t>(kLiftTick) - 20 ? simFrame::kForward : glm::vec3(0.f);
        input.moveStick = glm::vec2(glm::length(input.moveDirectionWorld), 0.f);
        return input;
    }
    static std::span<const goldenTraceScene::Character> characters() { return kCharacters; }
    static std::span<const goldenTraceScene::SpawnPoint> spawnTable() { return kSpawns; }
    static std::span<const goldenTraceScene::Teleport> teleports() { return kTeleports; }
};

struct NoLocalInput
{
    bool hasInputComponent() const { return false; }
    glm::vec3 buildAimDirection() const { return simFrame::kForward; }
};

using Scene = goldenTraceScene::Scene<RampScenario>;

PresentationInput recordOf(const Scene& scene, std::uint32_t tick, float presentedAbove = 0.f)
{
    const simulatableBrawler::AllState& all = scene.storage.template get<SimulatableBrawler>(kWalker).getAllState();
    const glm::vec3 root = all.getState().get<brawlerMovementSimulation::State>().bodyState.position + simFrame::kUp * presentedAbove;
    return brawlerPresentation::presentationInputOf(all.getState(), brawlerPresentation::PresentationClock{tick, RampScenario::kDtSeconds},
        static_cast<SimCharacterId>(kWalker), root, static_cast<const NoLocalInput*>(nullptr), brawlerPresentation::kDefaultFacingRule,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt, brawlerPresentation::groundFactsOf(all.getDerivedState()));
}

float heightAboveGround(const PresentationInput& record)
{
    return glm::dot(record.root - record.groundPoint, record.groundNormal) / record.groundNormal.y;
}

struct Truth
{
    std::vector<PresentationInput> records = std::vector<PresentationInput>(kLastTick + 1u);
    std::vector<simulatableBrawler::State> states = std::vector<simulatableBrawler::State>(kLastTick + 1u);
    std::vector<std::uint32_t> changeTicks;
};

Truth theAuthoritysRun()
{
    RampScenario::inputShiftTicks = 0;
    Truth truth;
    Scene scene(std::nullopt, 1.f);
    truth.records[0].groundNormal = simFrame::kUp;
    for (std::uint32_t tick = 1u; tick <= kLastTick; ++tick)
    {
        scene.step(tick);
        truth.records[tick] = recordOf(scene, tick);
        truth.states[tick] = scene.storage.get<SimulatableBrawler>(kWalker).getAllState().getState();
        if (truth.records[tick].groundNormal != truth.records[tick - 1u].groundNormal)
            truth.changeTicks.push_back(tick);
    }
    return truth;
}

struct Correction
{
    std::uint32_t restoredTick;
    std::uint32_t arrivesAtTick;
};

std::vector<PresentationInput> correctedRun(const Truth& truth, const Correction& correction, std::int32_t predictedShiftTicks)
{
    std::vector<PresentationInput> records(correction.arrivesAtTick + 1u);
    Scene client(std::nullopt, 1.f);
    RampScenario::inputShiftTicks = predictedShiftTicks;
    for (std::uint32_t tick = 1u; tick <= correction.arrivesAtTick; ++tick)
        client.step(tick);
    RampScenario::inputShiftTicks = 0;
    SimulatableBrawler& corrected = client.storage.get<SimulatableBrawler>(kWalker);
    corrected.editAllState().editState() = truth.states[correction.restoredTick];
    corrected.firstResimStep(client.bodies, 0);
    for (std::uint32_t tick = correction.restoredTick + 1u; tick <= correction.arrivesAtTick; ++tick)
    {
        client.step(tick);
        records[tick] = recordOf(client, tick);
    }
    return records;
}

} // namespace
} // namespace groundChangeTests

TEST_CASE("GroundChange.TheRecordHasTheTickAndTheGroundOfTheTickBefore", "[CharacterViz][GroundChange]")
{
    using namespace groundChangeTests;
    const Truth truth = theAuthoritysRun();
    REQUIRE(truth.changeTicks.size() == 5u);
    std::size_t seen = 0u;
    for (std::uint32_t tick = 1u; tick <= kLastTick; ++tick)
    {
        const PresentationInput& record = truth.records[tick];
        INFO("tick " << tick);
        if (seen < truth.changeTicks.size() && truth.changeTicks[seen] == tick)
            ++seen;
        REQUIRE(record.groundChange.has_value() == (seen > 0u));
        REQUIRE(record.groundChangeBefore.has_value() == (seen > 1u));
        const auto isTheChangeOf = [&](const GroundChange& change, std::uint32_t changeTick)
        {
            CHECK(change.atTick == changeTick);
            CHECK(change.normalBefore == truth.records[changeTick - 1u].groundNormal);
            CHECK(std::abs(change.rootHeightBefore - heightAboveGround(truth.records[changeTick - 1u])) < 1e-5f);
            const bool walkedOverIt = changeTick == truth.changeTicks[0] || changeTick == truth.changeTicks[1];
            REQUIRE(change.pointBefore.has_value() == walkedOverIt);
            if (walkedOverIt)
                CHECK(glm::length(*change.pointBefore - truth.records[changeTick - 1u].groundPoint) < 1e-5f);
        };
        if (seen > 0u)
            isTheChangeOf(*record.groundChange, truth.changeTicks[seen - 1u]);
        if (seen > 1u)
            isTheChangeOf(*record.groundChangeBefore, truth.changeTicks[seen - 2u]);
    }
}

TEST_CASE("GroundChange.TheHeightBeforeFollowsThePresentedRootAndThePointStays", "[CharacterViz][GroundChange]")
{
    using namespace groundChangeTests;
    constexpr float kPresentedAbove = 0.07f;
    const Truth truth = theAuthoritysRun();
    Scene scene(std::nullopt, 1.f);
    for (std::uint32_t tick = 1u; tick <= truth.changeTicks[0]; ++tick)
        scene.step(tick);
    const PresentationInput record = recordOf(scene, truth.changeTicks[0], kPresentedAbove);
    REQUIRE(record.groundChange.has_value());
    CHECK(std::abs(record.groundChange->rootHeightBefore - truth.records[truth.changeTicks[0]].groundChange->rootHeightBefore - kPresentedAbove) < 1e-5f);
    CHECK(record.groundChange->pointBefore == truth.records[truth.changeTicks[0]].groundChange->pointBefore);
}

TEST_CASE("GroundChange.AResimulationFromBeforeTheChangeFindsTheAuthoritysTick", "[CharacterViz][GroundChange]")
{
    using namespace groundChangeTests;
    const Truth truth = theAuthoritysRun();
    const std::uint32_t toe = truth.changeTicks[0];
    for (const Correction& correction : {Correction{toe - 4u, toe + 3u}, Correction{toe - 1u, toe + 9u}, Correction{toe - 1u, toe + 3u}})
    {
        INFO("restored " << correction.restoredTick << ", arrives " << correction.arrivesAtTick << ", the change is at " << toe);
        const std::vector<PresentationInput> records = correctedRun(truth, correction, kLateInput);
        for (std::uint32_t tick = correction.restoredTick + 1u; tick <= correction.arrivesAtTick; ++tick)
        {
            INFO("tick " << tick);
            CHECK(records[tick].groundChangeBefore == truth.records[tick].groundChangeBefore);
            std::optional<GroundChange> found = records[tick].groundChange;
            const std::optional<GroundChange>& expected = truth.records[tick].groundChange;
            REQUIRE(found.has_value() == expected.has_value());
            if (!expected)
                continue;
            REQUIRE(found->pointBefore.has_value());
            CHECK(std::abs(glm::dot(*found->pointBefore - *expected->pointBefore, expected->normalBefore)) < 1e-5f);
            found->pointBefore = expected->pointBefore;
            CHECK(found == expected);
        }
    }
}

TEST_CASE("GroundChange.AResimulationFromAfterAChangeThePredictionMissedDatesItToItsFirstTick", "[CharacterViz][GroundChange]")
{
    using namespace groundChangeTests;
    const Truth truth = theAuthoritysRun();
    const std::uint32_t toe = truth.changeTicks[0];
    const Correction correction{toe + 2u, toe + 4u};
    const std::vector<PresentationInput> records = correctedRun(truth, correction, kLateInput);
    const PresentationInput& record = records[correction.arrivesAtTick];
    REQUIRE(record.groundChange.has_value());
    CHECK(record.groundNormal == truth.records[correction.arrivesAtTick].groundNormal);
    CHECK(record.groundChange->atTick == correction.restoredTick + 1u);
    CHECK(record.groundChange->normalBefore == simFrame::kUp);
}

TEST_CASE("GroundChange.AResimulationThatTakesAnEarlyPredictedChangeBackLeavesAPairThatEndsOnTheTrueOne", "[CharacterViz][GroundChange]")
{
    using namespace groundChangeTests;
    const Truth truth = theAuthoritysRun();
    const std::uint32_t toe = truth.changeTicks[0];
    const Correction correction{toe - 3u, toe + 3u};
    const std::vector<PresentationInput> records = correctedRun(truth, correction, kEarlyInput);
    const PresentationInput& record = records[correction.arrivesAtTick];
    CHECK(record.groundChange == truth.records[correction.arrivesAtTick].groundChange);
    REQUIRE(record.groundChangeBefore.has_value());
    CHECK(record.groundChangeBefore->atTick == correction.restoredTick + 1u);
    CHECK(record.groundChangeBefore->normalBefore == truth.records[toe].groundNormal);
}

TEST_CASE("GroundChange.AnEarlyPredictedChangeKeepsItsTickWhenTheResimulationStartsOnTheTrueOne", "[CharacterViz][GroundChange]")
{
    using namespace groundChangeTests;
    const Truth truth = theAuthoritysRun();
    const std::uint32_t toe = truth.changeTicks[0];
    for (const Correction& correction : {Correction{toe - 1u, toe + 3u}, Correction{toe + 2u, toe + 4u}})
    {
        INFO("restored " << correction.restoredTick << ", arrives " << correction.arrivesAtTick << ", the change is at " << toe);
        const std::vector<PresentationInput> records = correctedRun(truth, correction, kEarlyInput);
        const PresentationInput& record = records[correction.arrivesAtTick];
        REQUIRE(record.groundChange.has_value());
        CHECK(record.groundNormal == truth.records[correction.arrivesAtTick].groundNormal);
        CHECK(record.groundChange->atTick == toe - static_cast<std::uint32_t>(kEarlyInput));
        CHECK_FALSE(record.groundChangeBefore.has_value());
    }
}

#endif // OG_GROUND_CHANGE_TEST_HAS_JOLT

#endif // WITH_LOW_LEVEL_TESTS
