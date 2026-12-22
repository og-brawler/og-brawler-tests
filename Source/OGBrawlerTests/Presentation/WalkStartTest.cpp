// SPDX-License-Identifier: BUSL-1.1
// docs/WalkStartTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
#include "OGBrawler/Presentation/BrawlerPresentation.h"

#if __has_include("OGSimulationJolt/JoltWorld.h")
#include "../GoldenTrace/GoldenTraceScenario.h"
#include "../GoldenTrace/GoldenTraceScene.h"
#define OG_WALK_START_TEST_HAS_JOLT 1
#else
#define OG_WALK_START_TEST_HAS_JOLT 0
#endif

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

TEST_CASE("WalkStart.IsKeptWhileTheWalkGoesOnAndNeverComesFromALaterTick", "[CharacterViz][WalkStart]")
{
    using brawlerMovementSimulation::WalkStart;
    using brawlerMovementSimulation::walkStartAfter;
    const glm::vec3 first = simFrame::kRight;
    const glm::vec3 later = simFrame::kForward;
    const auto isStart = [](const std::optional<WalkStart>& start, std::uint32_t tick, const glm::vec3& velocity)
    { return start.has_value() && start->tick == tick && start->velocityWorld == velocity && start->aimDirection == -velocity; };

    const std::optional<WalkStart> started = walkStartAfter(std::nullopt, true, 50u, first, -first);
    CHECK(isStart(started, 50u, first));
    CHECK(isStart(walkStartAfter(started, true, 51u, later, -later), 50u, first));
    CHECK_FALSE(walkStartAfter(started, false, 51u, later, -later).has_value());
    CHECK(isStart(walkStartAfter(started, true, 50u, later, -later), 50u, later));
    CHECK(isStart(walkStartAfter(started, true, 48u, later, -later), 48u, later));
}

#if OG_WALK_START_TEST_HAS_JOLT

namespace walkStartTests
{
namespace
{

using brawlerPresentation::PresentationInput;

constexpr unsigned int kWalker = 1u;
constexpr unsigned int kBlocked = 2u;
constexpr std::uint32_t kWalkTick = 40u;
constexpr std::uint32_t kReleaseTick = 60u;
constexpr std::uint32_t kSecondWalkTick = 80u;
constexpr std::uint32_t kTurnTick = 90u;
constexpr std::uint32_t kTeleportTick = 110u;
constexpr std::uint32_t kPressTick = 130u;
constexpr std::uint32_t kLastTick = 220u;

struct Scenario
{
    static constexpr const char* kGenerator = "WalkStart";
    static constexpr float kDtSeconds = 1.f / 60.f;
    static constexpr std::uint32_t kScenarioTicks = kLastTick;
    static constexpr glm::vec3 kSpawnWalker{0.f, 1.06f, 0.f};
    static constexpr glm::vec3 kSpawnBlocked{-10.f, 1.06f, 0.f};
    static constexpr goldenTraceScene::Character kCharacters[] = {{kWalker, 0u, "A.", kSpawnWalker}, {kBlocked, 1u, "B.", kSpawnBlocked}};
    static constexpr goldenTraceScene::SpawnPoint kSpawns[] = {{0u, kSpawnWalker}, {1u, kSpawnBlocked}};
    static constexpr goldenTraceScene::Teleport kTeleports[] = {{kWalker, kTeleportTick, {3.f, 1.06f, 3.f}}};

    static bool isSampleTick(std::uint32_t) { return false; }
    static StaticWorldDescription statics()
    {
        const glm::quat identity(1.f, 0.f, 0.f, 0.f);
        StaticWorldDescription description;
        description.shapes.push_back(goldenTraceScenario::staticBox({0.f, -0.25f, 0.f}, identity, {30.f, 0.25f, 30.f}, 1u));
        description.shapes.push_back(
            goldenTraceScenario::staticBox(kSpawnBlocked + simFrame::kRight * 1.f, identity, {0.25f, 3.f, 3.f}, 2u));
        return description;
    }
    static simulatableBrawler::StaticData staticData(float gravityScale) { return goldenTraceScenario::scenarioStaticData(gravityScale); }
    static simulatableBrawler::PlayerInput inputAt(unsigned int id, std::uint32_t tick)
    {
        simulatableBrawler::PlayerInput input = simulatableBrawler::getZeroPlayerInput();
        input.aimDirection = simFrame::kForward;
        glm::vec3 move(0.f);
        if (id == kBlocked)
            move = tick >= kWalkTick ? simFrame::kRight : glm::vec3(0.f);
        else if (tick >= kSecondWalkTick)
            move = simFrame::kForward;
        else if (tick >= kWalkTick && tick < kReleaseTick)
            move = simFrame::kRight;
        if (id == kWalker && tick >= kTurnTick)
            input.aimDirection = simFrame::kRight;
        input.moveDirectionWorld = move;
        input.moveStick = glm::vec2(glm::length(move), 0.f);
        input.attackLeft = id == kWalker && tick == kPressTick;
        return input;
    }
    static std::span<const goldenTraceScene::Character> characters() { return kCharacters; }
    static std::span<const goldenTraceScene::SpawnPoint> spawnTable() { return kSpawns; }
    static std::span<const goldenTraceScene::Teleport> teleports() { return kTeleports; }
};

struct Frame
{
    PresentationInput record;
    float movedM = 0.f;
};

template <typename ScenarioT>
PresentationInput recordOf(const goldenTraceScene::Scene<ScenarioT>& scene, unsigned int id, std::uint32_t tick)
{
    const auto& all = scene.storage.template get<SimulatableBrawler>(id).getAllState();
    struct NoLocalInput
    {
        bool hasInputComponent() const { return false; }
        glm::vec3 buildAimDirection() const { return simFrame::kForward; }
    };
    return brawlerPresentation::presentationInputOf(all.getState(),
        brawlerPresentation::PresentationClock{tick, ScenarioT::kDtSeconds}, static_cast<SimCharacterId>(id),
        all.getState().template get<brawlerMovementSimulation::State>().bodyState.position, static_cast<const NoLocalInput*>(nullptr),
        brawlerPresentation::kDefaultFacingRule, std::nullopt, std::nullopt,
        all.getDerivedState().template get<brawlerMovementSimulation::DerivedState>().walkStart);
}

struct Watched
{
    unsigned int id = 0u;
    glm::vec3 last{0.f};

    Frame after(const goldenTraceScene::Scene<Scenario>& scene, std::uint32_t tick)
    {
        const PresentationInput record = recordOf(scene, id, tick);
        const float moved = glm::length(simFrame::flatten(record.root - last));
        last = record.root;
        return Frame{record, moved};
    }
};

struct LatePredictionScenario : Scenario
{
    static constexpr std::uint32_t kInputLateTicks = 6u;
    static inline bool predicting = false;

    static simulatableBrawler::PlayerInput inputAt(unsigned int id, std::uint32_t tick)
    {
        return Scenario::inputAt(id, predicting ? tick - kInputLateTicks : tick);
    }
};

struct Correction
{
    std::uint32_t restoredTick = 0u;
    std::uint32_t arrivesAtTick = 0u;
};

bool sameWalk(const PresentationInput& a, const PresentationInput& b)
{
    return a.walk.has_value() == b.walk.has_value()
        && (!a.walk || (a.walk->ticks == b.walk->ticks && a.walk->startMoveWorld == b.walk->startMoveWorld
            && a.walk->startAimWorld == b.walk->startAimWorld));
}

} // namespace
} // namespace walkStartTests

TEST_CASE("WalkStart.CountsFromTheTickAfterTheCapsuleFirstMovedAndEndsWithTheMovement", "[CharacterViz][WalkStart]")
{
    using namespace walkStartTests;
    goldenTraceScene::Scene<Scenario> scene(std::nullopt, 1.f);
    Watched walker{kWalker};
    std::optional<std::uint32_t> firstMovedTick;
    std::uint32_t walkingFrames = 0u;
    for (std::uint32_t tick = 1u; tick < kSecondWalkTick; ++tick)
    {
        scene.step(tick);
        const Frame frame = walker.after(scene, tick);
        INFO("tick " << tick << " moved " << frame.movedM);
        if (tick < 20u)
            continue;
        if (!firstMovedTick && frame.movedM > 0.001f)
            firstMovedTick = tick;
        const bool simulatedWalk = firstMovedTick.has_value() && tick > *firstMovedTick && frame.movedM > 0.001f;
        CHECK(frame.record.walk.has_value() == simulatedWalk);
        if (!frame.record.walk || !firstMovedTick)
            continue;
        ++walkingFrames;
        CHECK(frame.record.walk->ticks == tick - *firstMovedTick);
        CHECK(glm::length(glm::normalize(frame.record.walk->startMoveWorld) - glm::vec2(-1.f, 0.f)) < 1e-4f);
        CHECK(glm::length(frame.record.walk->startAimWorld - glm::vec2(0.f, 1.f)) < 1e-6f);
    }
    CHECK(firstMovedTick == std::optional<std::uint32_t>(kWalkTick));
    CHECK(walkingFrames >= kReleaseTick - kWalkTick);
}

TEST_CASE("WalkStart.KeepsItsDirectionsThroughATurnAndRestartsAfterATeleportAndAnAttack", "[CharacterViz][WalkStart]")
{
    using namespace walkStartTests;
    goldenTraceScene::Scene<Scenario> scene(std::nullopt, 1.f);
    Watched walker{kWalker};
    std::uint32_t attackingTicks = 0u;
    std::optional<std::uint32_t> restartedTick;
    for (std::uint32_t tick = 1u; tick <= kLastTick; ++tick)
    {
        scene.step(tick);
        const Frame frame = walker.after(scene, tick);
        const std::optional<brawlerPresentation::WalkProgress>& walk = frame.record.walk;
        INFO("tick " << tick);
        if (tick > kSecondWalkTick && tick < kTeleportTick)
        {
            REQUIRE(walk.has_value());
            CHECK(walk->ticks == tick - kSecondWalkTick);
            CHECK(glm::length(walk->startAimWorld - glm::vec2(0.f, 1.f)) < 1e-6f);
        }
        if (tick == kTeleportTick)
            CHECK_FALSE(walk.has_value());
        if (tick > kTeleportTick && tick < kPressTick)
        {
            REQUIRE(walk.has_value());
            CHECK(walk->ticks == tick - kTeleportTick);
            CHECK(glm::length(walk->startAimWorld - glm::vec2(-1.f, 0.f)) < 1e-6f);
        }
        if (frame.record.machineState == brawlerPresentation::PresentedMachineState::Attacking)
        {
            ++attackingTicks;
            CHECK_FALSE(walk.has_value());
        }
        else if (tick > kPressTick && walk && !restartedTick)
        {
            restartedTick = tick;
            CHECK(walk->ticks == 1u);
        }
    }
    CHECK(attackingTicks > 20u);
    CHECK(restartedTick.has_value());
}

TEST_CASE("WalkStart.ACharacterPushingIntoAWallNeverGetsPastItsFirstWalkingTick", "[CharacterViz][WalkStart]")
{
    using namespace walkStartTests;
    goldenTraceScene::Scene<Scenario> scene(std::nullopt, 1.f);
    Watched blocked{kBlocked};
    std::uint32_t walkingFrames = 0u;
    std::uint32_t pressedFrames = 0u;
    std::uint32_t stillFrames = 0u;
    for (std::uint32_t tick = 1u; tick <= kLastTick; ++tick)
    {
        scene.step(tick);
        const Frame frame = blocked.after(scene, tick);
        INFO("tick " << tick << " moved " << frame.movedM);
        walkingFrames += frame.record.walk ? 1u : 0u;
        if (tick < kLastTick - 60u)
            continue;
        ++pressedFrames;
        CHECK((!frame.record.walk || frame.record.walk->ticks == 1u));
        CHECK(glm::length(frame.record.planarVelocityWorld) > 5.f);
        stillFrames += frame.record.walk ? 0u : 1u;
    }
    CHECK(stillFrames >= 40u);
    CHECK(walkingFrames > 0u);
    CHECK(pressedFrames == 61u);
}

TEST_CASE("WalkStart.AResimulationCountsTheWalkFromTheAuthoritysStart", "[CharacterViz][WalkStart]")
{
    using namespace walkStartTests;
    using CorrectedScene = goldenTraceScene::Scene<LatePredictionScenario>;
    constexpr Correction kCorrections[] = {{kWalkTick, 50u}, {57u, 64u}, {kSecondWalkTick, 92u}};
    constexpr std::uint32_t kLastComparedTick = kTeleportTick - 1u;

    LatePredictionScenario::predicting = false;
    std::vector<PresentationInput> truth(kLastComparedTick + 1u);
    std::vector<simulatableBrawler::State> states(kLastComparedTick + 1u);
    CorrectedScene authority(std::nullopt, 1.f);
    for (std::uint32_t tick = 1u; tick <= kLastComparedTick; ++tick)
    {
        authority.step(tick);
        truth[tick] = recordOf(authority, kWalker, tick);
        states[tick] = authority.storage.get<SimulatableBrawler>(kWalker).getAllState().getState();
    }

    CorrectedScene client(std::nullopt, 1.f);
    std::uint32_t resimulatedWalkTicks = 0u;
    std::uint32_t tick = 1u;
    const auto stepAndCompare = [&](std::uint32_t lastTick, bool resimulated)
    {
        for (; tick <= lastTick; ++tick)
        {
            client.step(tick);
            const PresentationInput record = recordOf(client, kWalker, tick);
            INFO("tick " << tick << (resimulated ? " (resimulated)" : "") << ", walk " << (record.walk ? record.walk->ticks : 0u)
                << ", the authority's " << (truth[tick].walk ? truth[tick].walk->ticks : 0u));
            CHECK(sameWalk(record, truth[tick]));
            if (record.walk)
                CHECK(record.walk->ticks == tick - (tick < kSecondWalkTick ? kWalkTick : kSecondWalkTick));
            resimulatedWalkTicks += resimulated && record.walk ? 1u : 0u;
        }
    };
    for (const Correction& correction : kCorrections)
    {
        INFO("the correction to tick " << correction.restoredTick);
        stepAndCompare(correction.restoredTick, false);
        std::uint32_t mispredictedTicks = 0u;
        LatePredictionScenario::predicting = true;
        for (; tick <= correction.arrivesAtTick; ++tick)
        {
            client.step(tick);
            mispredictedTicks += recordOf(client, kWalker, tick).root == truth[tick].root ? 0u : 1u;
        }
        LatePredictionScenario::predicting = false;
        CHECK(mispredictedTicks > 0u);

        SimulatableBrawler& corrected = client.storage.get<SimulatableBrawler>(kWalker);
        corrected.editAllState().editState() = states[correction.restoredTick];
        corrected.firstResimStep(client.bodies, 0);
        tick = correction.restoredTick + 1u;
        stepAndCompare(correction.arrivesAtTick, true);
    }
    stepAndCompare(kLastComparedTick, false);
    CHECK(resimulatedWalkTicks > 20u);
}

#endif // OG_WALK_START_TEST_HAS_JOLT

#endif // WITH_LOW_LEVEL_TESTS
