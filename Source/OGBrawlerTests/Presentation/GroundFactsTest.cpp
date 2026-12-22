// SPDX-License-Identifier: BUSL-1.1
// docs/GroundFactsTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/Presentation/BrawlerPresentation.h"

#if __has_include("OGSimulationJolt/JoltWorld.h")

#include "../GoldenTrace/GoldenTraceScenario.h"
#include "../GoldenTrace/GoldenTraceScene.h"

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <vector>

namespace groundFactsTests
{
namespace
{

using brawlerPresentation::PresentationInput;

constexpr unsigned int kSwinger = 1u;
constexpr unsigned int kWalker = 2u;
constexpr std::uint32_t kSettledTick = 40u;
constexpr std::uint32_t kSideSwingTick = 60u;
constexpr std::uint32_t kOverheadTick = 130u;
constexpr std::uint32_t kThrowTick = 200u;
constexpr std::uint32_t kDropTick = 230u;
constexpr std::uint32_t kLastTick = 250u;
constexpr float kDrop = 5.f;
constexpr glm::vec3 kDiagonalAim{0.70710678f, 0.f, -0.70710678f};
constexpr glm::vec3 kDiagonalRight{0.70710678f, 0.f, 0.70710678f};

inline glm::vec3 slopeNormal(int degrees)
{
    const float angle = glm::radians(static_cast<float>(degrees));
    return glm::vec3(0.f, std::cos(angle), std::sin(angle));
}

template <int kSlopeDegrees>
struct Scenario
{
    static constexpr const char* kGenerator = "GroundFacts";
    static constexpr float kDtSeconds = 1.f / 60.f;
    static constexpr std::uint32_t kScenarioTicks = kLastTick;
    static constexpr glm::vec3 kSpawnSwinger{0.f, 1.2f, 0.f};
    static constexpr glm::vec3 kSpawnWalker{-6.f, 1.2f, 0.f};
    static constexpr goldenTraceScene::Character kCharacters[] = {{kSwinger, 0u, "A.", kSpawnSwinger}, {kWalker, 1u, "B.", kSpawnWalker}};
    static constexpr goldenTraceScene::SpawnPoint kSpawns[] = {{0u, kSpawnSwinger}, {1u, kSpawnWalker}};
    static constexpr goldenTraceScene::Teleport kTeleports[] = {{kWalker, kDropTick, {-6.f, kDrop, 0.f}}};

    static bool isSampleTick(std::uint32_t) { return false; }
    static StaticWorldDescription statics()
    {
        constexpr float kHalfThickness = 0.5f;
        const float half = 0.5f * glm::radians(static_cast<float>(kSlopeDegrees));
        StaticWorldDescription description;
        description.shapes.push_back(goldenTraceScenario::staticBox(slopeNormal(kSlopeDegrees) * -kHalfThickness,
            glm::quat(std::cos(half), std::sin(half), 0.f, 0.f), {30.f, kHalfThickness, 30.f}, 1u));
        return description;
    }
    static simulatableBrawler::StaticData staticData(float gravityScale) { return goldenTraceScenario::scenarioStaticData(gravityScale); }
    static simulatableBrawler::PlayerInput inputAt(unsigned int id, std::uint32_t tick)
    {
        simulatableBrawler::PlayerInput input = simulatableBrawler::getZeroPlayerInput();
        input.aimDirection = simFrame::kForward;
        glm::vec3 move(0.f);
        if (id == kSwinger)
        {
            input.aimDirection = tick <= kSideSwingTick + 5u ? kDiagonalAim : tick < kOverheadTick ? simFrame::kLeft : -simFrame::kForward;
            input.attackLeft = tick == kSideSwingTick || tick == kOverheadTick;
            move = tick == kSideSwingTick ? kDiagonalRight : glm::vec3(0.f);
            input.triggeredActionId = tick == kThrowTick ? inputSequence::kHadoukenActionId : inputSequence::kNoMatch;
        }
        else if (tick >= kSettledTick && tick < 100u)
            move = simFrame::kForward;
        else if (tick >= 100u && tick < 160u)
            move = simFrame::kRight;
        else if (tick >= 160u && tick < 220u)
            move = -simFrame::kForward;
        input.moveDirectionWorld = move;
        input.moveStick = glm::vec2(glm::length(move), 0.f);
        return input;
    }
    static std::span<const goldenTraceScene::Character> characters() { return kCharacters; }
    static std::span<const goldenTraceScene::SpawnPoint> spawnTable() { return kSpawns; }
    static std::span<const goldenTraceScene::Teleport> teleports() { return kTeleports; }
};

struct ForwardSwings : Scenario<0>
{
    static simulatableBrawler::PlayerInput inputAt(unsigned int id, std::uint32_t tick)
    {
        simulatableBrawler::PlayerInput input = Scenario<0>::inputAt(id, tick);
        input.aimDirection = simFrame::kForward;
        return input;
    }
};

struct NoLocalInput
{
    bool hasInputComponent() const { return false; }
    glm::vec3 buildAimDirection() const { return simFrame::kForward; }
};

struct DisplayRuntime
{
    struct Clock
    {
        unsigned int predictionTick = 0u;
        float stepDeltaSeconds = 1.f / 60.f;
    };
    struct Tier
    {
        std::int32_t clientEffectiveInputDelayTicks = 0;
    };
    struct Snapshot
    {
        Clock clock;
        Tier tier;
    };
    struct NoCaptures
    {
        const simulatableBrawler::PlayerInput* at(std::uint32_t) const { return nullptr; }
    };
    struct Entry
    {
        RelayedInputArrivalRing relayedInputArrivals;
        RelayedReadObservationRing relayedReadObservations;
        NoCaptures localCaptures;
    };

    const simulatableBrawler::AllState* state = nullptr;
    Snapshot snapshot;
    std::optional<simulatableBrawler::PlayerInput> relayed;
    Entry entry;

    std::optional<simulatableBrawler::PlayerInput> getLastRelayedInput(unsigned int) const { return relayed; }
    const Entry* findDisplayEntry(unsigned int) const { return &entry; }
    const simulatableBrawler::AllState* findDisplayVizState(unsigned int) const { return state; }
    const Snapshot* getDisplaySnapshot() const { return &snapshot; }
};

template <typename ScenarioT>
struct Stage
{
    goldenTraceScene::Scene<ScenarioT> scene{std::nullopt, 1.f};

    const simulatableBrawler::AllState& stateOf(unsigned int id) const
    {
        return scene.storage.template get<SimulatableBrawler>(id).getAllState();
    }
    PresentationInput recordOf(unsigned int id, std::uint32_t tick) const
    {
        DisplayRuntime runtime;
        runtime.state = &stateOf(id);
        runtime.snapshot.clock.predictionTick = tick;
        runtime.relayed = ScenarioT::inputAt(id, tick);
        const glm::vec3 root = stateOf(id).getState().template get<brawlerMovementSimulation::State>().bodyState.position;
        const std::optional<PresentationInput> record = brawlerPresentation::presentationInputOf(runtime,
            static_cast<SimCharacterId>(id), root, static_cast<const NoLocalInput*>(nullptr));
        REQUIRE(record.has_value());
        return *record;
    }
};

struct RecordHash
{
    std::uint64_t value = 0xCBF29CE484222325ull;

    void add(std::uint32_t word)
    {
        for (int byte = 0; byte < 4; ++byte)
        {
            value ^= (word >> (8 * byte)) & 0xFFu;
            value *= 0x00000100000001B3ull;
        }
    }
    void add(float number) { add(std::bit_cast<std::uint32_t>(number)); }
    void add(const glm::vec2& v) { add(v.x), add(v.y); }
    void add(const glm::vec3& v) { add(v.x), add(v.y), add(v.z); }
    void add(const glm::quat& q) { add(q.w), add(q.x), add(q.y), add(q.z); }

    void add(const PresentationInput& record)
    {
        add(static_cast<std::uint32_t>(record.simId));
        add(record.clock.displayTick), add(record.clock.stepSeconds), add(record.flags);
        add(record.root), add(record.facing), add(record.guardUp), add(record.simFacingWorld), add(record.planarVelocityWorld);
        add(static_cast<std::uint32_t>(record.machineState)), add(static_cast<std::uint32_t>(record.hitReaction));
        add(static_cast<std::uint32_t>(record.hitTargetCount)), add(record.swingSequence);
        add(static_cast<std::uint32_t>(record.ticksInState)), add(static_cast<std::uint32_t>(record.swingTicks));
        add(record.respawnAtTick), add(record.simFacing);
        add(record.intent ? 1u : 0u), add(record.newestInputActions ? 1u : 0u);
        add(record.walk ? 1u : 0u), add(record.predictedAttack ? 1u : 0u);
        if (record.intent)
            add(record.intent->aimWorld), add(record.intent->moveWorld);
        if (record.newestInputActions)
        {
            add(record.newestInputActions->attackLeft ? 1u : 0u), add(record.newestInputActions->attackRight ? 1u : 0u);
            add(record.newestInputActions->triggeredActionId), add(record.newestInputActions->appliesAtTick.value_or(0xFFFFFFFFu));
        }
        if (record.walk)
            add(record.walk->ticks), add(record.walk->startMoveWorld), add(record.walk->startAimWorld);
        if (record.predictedAttack)
            add(record.predictedAttack->swingSequence), add(record.predictedAttack->startsAtTick);
    }

    void add(const brawlerPresentation::BrawlerPoseFrame& pose)
    {
        add(static_cast<std::uint32_t>(pose.simId)), add(static_cast<std::uint32_t>(pose.tintIndex)), add(pose.flags);
        add(pose.rootPosition), add(pose.facing), add(pose.guardUp);
        add(static_cast<std::uint32_t>(pose.machineState)), add(static_cast<std::uint32_t>(pose.activeAttackSequence));
    }
};

constexpr std::uint32_t kPinEveryTicks = 50u;
constexpr std::array<std::uint64_t, 5> kFlatPins{0xA7CA7F09D2DD14F5ull, 0x326712E19D4A505Full, 0xC5EE473202D185D4ull,
    0x8F0F1242CC922499ull, 0x9307C2644E20176Cull};

template <typename T>
bool sameBits(const T& a, const T& b)
{
    static_assert(sizeof(T) % sizeof(std::uint32_t) == 0u, "sameBits compares a float vector or quaternion word by word");
    using Words = std::array<std::uint32_t, sizeof(T) / sizeof(std::uint32_t)>;
    return std::bit_cast<Words>(a) == std::bit_cast<Words>(b);
}

glm::vec3 sampledNormalOf(const simulatableBrawler::AllState& all)
{
    return all.getDerivedState().get<brawlerGround::GroundSample>().normal;
}

glm::vec3 probePointOf(const simulatableBrawler::AllState& all)
{
    return all.getDerivedState().get<brawlerMovementSimulation::DerivedState>().lastProbePoint;
}

float worstTurnDifference(const glm::quat& frame, const dAttackRadialSimulation::InitialConditions& initialConditions)
{
    const glm::mat3 swing(
        simTrig::rotate(glm::mat4(1.f), initialConditions.initialAimAngle, initialConditions.initialAimRotationAxis));
    float worst = 0.f;
    for (const glm::vec3& axis : {simFrame::kRight, simFrame::kUp, simFrame::kForward})
        worst = std::max(worst, glm::length(frame * axis - swing * axis));
    return worst;
}

struct Range
{
    float low = 1e9f;
    float high = -1e9f;
    void add(float value) { low = std::min(low, value), high = std::max(high, value); }
};

template <int kSlopeDegrees>
void checkTheGroundUnderTheRoot()
{
    using namespace brawlerPresentation;
    const glm::vec3 up = slopeNormal(kSlopeDegrees);
    Stage<Scenario<kSlopeDegrees>> stage;
    Range standing;
    Range walking;
    Range across;
    float worstOffPlane = 0.f;
    for (std::uint32_t tick = 1u; tick < kDropTick; ++tick)
    {
        stage.scene.step(tick);
        if (tick < kSettledTick)
            continue;
        for (const unsigned int id : {kSwinger, kWalker})
        {
            const PresentationInput record = stage.recordOf(id, tick);
            INFO("slope " << kSlopeDegrees << " character " << id << " tick " << tick);
            CHECK(hasFlag(record, kPresentationFlagSupported));
            CHECK(sameBits(record.groundPoint, probePointOf(stage.stateOf(id))));
            worstOffPlane = std::max(worstOffPlane, std::abs(glm::dot(record.groundPoint, up)));
            const glm::vec3 fromPoint = record.root - record.groundPoint;
            const float above = glm::dot(fromPoint, record.groundNormal) / record.groundNormal.y;
            (id == kSwinger ? standing : walking).add(above);
            across.add(glm::dot(fromPoint, record.groundNormal));
        }
    }
    const float level = stage.scene.staticData.m_movementStaticData.rideHeight + stage.scene.staticData.m_movementStaticData.capsuleHalfHeight;
    const float probeRadius = stage.scene.staticData.m_movementStaticData.capsuleRadius - brawlerMovementSimulation::kProbeShrink;
    const float expected = level + probeRadius * (1.f / up.y - 1.f);
    std::printf("[GroundFacts.slope] %d deg: root above the ground, straight down: standing %.3f to %.3f cm, walking %.3f to %.3f cm, "
        "expected %.3f cm; square to the ground %.3f to %.3f cm; probe point off the plane by at most %.5f cm\n",
        kSlopeDegrees, standing.low * 100.f, standing.high * 100.f, walking.low * 100.f, walking.high * 100.f, expected * 100.f,
        across.low * 100.f, across.high * 100.f, worstOffPlane * 100.f);
    CHECK(std::abs(level - kRootAboveLevelGround) < 1e-6f);
    CHECK(worstOffPlane < 1e-4f);
    CHECK(standing.low > expected - 0.005f);
    CHECK(standing.high < expected + 0.005f);
    CHECK(walking.low > expected - 0.02f);
    CHECK(walking.high < expected + 0.02f);
}

} // namespace
} // namespace groundFactsTests

using namespace groundFactsTests;

TEST_CASE("GroundFacts.OnFlatGroundTheRecordAndThePoseAreWhatTheyWere", "[CharacterViz][GroundFacts]")
{
    Stage<Scenario<0>> stage;
    RecordHash hash;
    std::uint32_t swingTicks = 0u;
    std::uint32_t walkTicks = 0u;
    std::uint32_t throwTicks = 0u;
    for (std::uint32_t tick = 1u; tick <= kLastTick; ++tick)
    {
        stage.scene.step(tick);
        for (const unsigned int id : {kSwinger, kWalker})
        {
            const PresentationInput record = stage.recordOf(id, tick);
            hash.add(record);
            hash.add(brawlerPresentation::poseFrameOf(record));
            swingTicks += brawlerPresentation::isSwing(record) ? 1u : 0u;
            walkTicks += record.walk ? 1u : 0u;
            throwTicks += record.swingSequence == brawlerPresentation::kThrowSequence ? 1u : 0u;
        }
        if (tick % kPinEveryTicks == 0u)
        {
            INFO("ticks up to " << tick);
            CHECK(hash.value == kFlatPins[tick / kPinEveryTicks - 1u]);
        }
    }
    CHECK(swingTicks == 77u);
    CHECK(walkTicks == 181u);
    CHECK(throwTicks == 45u);
}

TEST_CASE("GroundFacts.OnFlatGroundTheNormalIsUpAndTheSwingFrameOnlyTurns", "[CharacterViz][GroundFacts]")
{
    using namespace brawlerPresentation;
    const glm::quat identity(1.f, 0.f, 0.f, 0.f);
    Stage<Scenario<0>> stage;
    Stage<ForwardSwings> forward;
    std::uint32_t swingTicks = 0u;
    std::uint32_t forwardSwingTicks = 0u;
    for (std::uint32_t tick = 1u; tick <= kLastTick; ++tick)
    {
        stage.scene.step(tick);
        forward.scene.step(tick);
        INFO("tick " << tick);
        for (const unsigned int id : {kSwinger, kWalker})
        {
            const PresentationInput record = stage.recordOf(id, tick);
            CHECK(sameBits(record.groundNormal, simFrame::kUp));
            if (!isSwing(record))
            {
                CHECK(sameBits(record.swingFrame, identity));
                continue;
            }
            ++swingTicks;
            const glm::vec3 aimAtThePress = record.ticksInState + kSideSwingTick == tick ? kDiagonalAim : -simFrame::kForward;
            CHECK(glm::length(record.swingFrame * simFrame::kUp - simFrame::kUp) < 1e-6f);
            CHECK(glm::length(record.swingFrame * simFrame::kForward - aimAtThePress) < 1e-6f);
        }
        const PresentationInput record = forward.recordOf(kSwinger, tick);
        CHECK(sameBits(record.swingFrame, identity));
        forwardSwingTicks += isSwing(record) ? 1u : 0u;
    }
    CHECK(swingTicks == 77u);
    CHECK(forwardSwingTicks > 60u);
}

TEST_CASE("GroundFacts.OnASlopeTheNormalAndTheSwingFrameAreTheSimulations", "[CharacterViz][GroundFacts]")
{
    using namespace brawlerPresentation;
    constexpr int kSlopeDegrees = 20;
    const glm::vec3 up = slopeNormal(kSlopeDegrees);
    Stage<Scenario<kSlopeDegrees>> stage;
    std::vector<glm::quat> frames;
    std::uint32_t swingTicks = 0u;
    std::uint32_t slopeTicks = 0u;
    bool wasSwinging = false;
    for (std::uint32_t tick = 1u; tick <= kLastTick; ++tick)
    {
        stage.scene.step(tick);
        INFO("tick " << tick);
        for (const unsigned int id : {kSwinger, kWalker})
        {
            const PresentationInput record = stage.recordOf(id, tick);
            CHECK(sameBits(record.groundNormal, sampledNormalOf(stage.stateOf(id))));
            if (tick >= kSettledTick && tick < kDropTick)
            {
                CHECK(glm::length(record.groundNormal - up) < 1e-6f);
                ++slopeTicks;
            }
        }
        const PresentationInput record = stage.recordOf(kSwinger, tick);
        const bool swinging = isSwing(record);
        if (swinging)
        {
            ++swingTicks;
            if (!wasSwinging)
                frames.push_back(record.swingFrame);
            const auto& initialConditions = stage.stateOf(kSwinger).getState().get<dAttackRadialSimulation::InitialConditions>();
            CHECK(worstTurnDifference(record.swingFrame, initialConditions) < 1e-6f);
            CHECK(glm::length(record.swingFrame * simFrame::kUp - up) < 1e-6f);
            CHECK(sameBits(record.swingFrame, frames.back()));
        }
        wasSwinging = swinging;
    }
    CHECK(slopeTicks == 2u * (kDropTick - kSettledTick));
    CHECK(swingTicks == 77u);
    REQUIRE(frames.size() == 2u);
    CHECK(glm::length(frames[0] * simFrame::kForward - frames[1] * simFrame::kForward) > 1.f);
}

TEST_CASE("GroundFacts.TheGroundPointAndTheNormalGiveTheFloorUnderTheRoot", "[CharacterViz][GroundFacts]")
{
    checkTheGroundUnderTheRoot<0>();
    checkTheGroundUnderTheRoot<10>();
    checkTheGroundUnderTheRoot<20>();
    checkTheGroundUnderTheRoot<30>();
}

TEST_CASE("GroundFacts.WithNoGroundInReachThePointIsBelowTheRootAndTheNormalIsUp", "[CharacterViz][GroundFacts]")
{
    using namespace brawlerPresentation;
    Stage<Scenario<20>> stage;
    std::uint32_t fallingTicks = 0u;
    for (std::uint32_t tick = 1u; tick <= kLastTick; ++tick)
    {
        stage.scene.step(tick);
        if (tick <= kDropTick)
            continue;
        INFO("tick " << tick);
        const PresentationInput record = stage.recordOf(kWalker, tick);
        CHECK_FALSE(hasFlag(record, kPresentationFlagSupported));
        CHECK(sameBits(probePointOf(stage.stateOf(kWalker)), glm::vec3(0.f)));
        CHECK(sameBits(record.groundNormal, simFrame::kUp));
        CHECK(sameBits(record.groundPoint, record.root - simFrame::kUp * kRootAboveLevelGround));
        ++fallingTicks;
    }
    CHECK(fallingTicks == kLastTick - kDropTick);
}

#endif // __has_include("OGSimulationJolt/JoltWorld.h")
#endif // WITH_LOW_LEVEL_TESTS
