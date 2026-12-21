// SPDX-License-Identifier: BUSL-1.1
// docs/NewestInputActionsTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/Presentation/NewestInputActions.h"

#include "OGBrawler/BrawlerMotionMatching.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGSimulation/Network/LocalInputCache.h"
#include "OGSimulation/Network/SimPayloadBuffers.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SimulationInputResolution.h"
#include "OGSimulation/SimulationObjectStorage.h"
#include "OGSimulation/SimulationReconciliation.h"
#include "OGSimulation/SimulationTimeContext.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cmath>
#include <cstdint>
#include <map>
#include <optional>
#include <tuple>
#include <unordered_map>

namespace newestInputActionsTests
{
namespace
{

using brawlerPresentation::NewestInputActions;
using simulatableBrawler::PlayerInput;

constexpr unsigned int kRemote = 2u;
constexpr unsigned int kLocal = 1u;

PlayerInput taggedInput(std::uint32_t captureTick)
{
    PlayerInput input = simulatableBrawler::getZeroPlayerInput();
    input.moveDirectionWorld = glm::vec3(static_cast<float>(captureTick), 0.f, 0.f);
    return input;
}

std::uint32_t captureTickOf(const PlayerInput& input)
{
    return static_cast<std::uint32_t>(std::lround(input.moveDirectionWorld.x));
}

struct ResolutionRig
{
    SimulationObjectStorage<SimulatableBrawler> storage;
    SimulationReconciliation<SimulatableBrawler> reconciliation{storage};
    SimulationInputResolution<SimulatableBrawler> resolution{storage, reconciliation};

    ResolutionRig()
    {
        resolution.setNeutralInput<SimulatableBrawler>(simulatableBrawler::getZeroPlayerInput());
    }

    void addCharacter(unsigned int id)
    {
        simulatableBrawler::StaticData staticData;
        storage.add<SimulatableBrawler>(id, SimulatableBrawler(staticData));
        reconciliation.createCacheFor<SimulatableBrawler>(id);
    }

    PlayerInput inputOnTick(std::uint32_t tick, unsigned int id)
    {
        const SimulationTimeStep step(tick, false, StepKind::Normal);
        const auto inputs = resolution.collectInputAll(step);
        reconciliation.allocateFrontierSlotsAll(step);
        reconciliation.postPredictionAll(step);
        return std::get<std::unordered_map<unsigned int, PlayerInput>>(inputs).at(id);
    }

    void relay(std::uint32_t captureTick, std::uint8_t delayTicks)
    {
        RelayRingBuffer ring;
        REQUIRE(ring.writeLatest<PlayerInput>(captureTick, delayTicks, taggedInput(captureTick), 1));
        resolution.ingestRelayRing<SimulatableBrawler>(kRemote, ring);
    }

    std::optional<std::uint32_t> relayedInputAppliesAtTick() const
    {
        const auto diagnostics = resolution.getDiagnostics();
        return brawlerPresentation::relayedInputAppliesAtTickOf(
            *diagnostics.relayedInputArrivals<SimulatableBrawler>(kRemote),
            *diagnostics.relayedReadObservations<SimulatableBrawler>(kRemote));
    }
};

RelayedReadObservation readOn(std::uint32_t simTick, std::uint32_t delayTicks, bool probeFormed = true)
{
    RelayedReadObservation read;
    read.simTick = simTick;
    read.probeTick = probeFormed ? simTick - delayTicks : 0u;
    read.probeTickFormed = probeFormed;
    return read;
}

glm::vec2 stickAt(float angle)
{
    return glm::vec2(std::cos(angle), -std::sin(angle));
}

PlayerInput backHeld(bool attackRight)
{
    PlayerInput input = simulatableBrawler::getZeroPlayerInput();
    input.aimDirection = simFrame::kForward;
    input.moveStick = stickAt(inputSequence::angle::Back);
    input.moveDirectionWorld = -simFrame::kForward;
    input.attackRight = attackRight;
    return input;
}

struct Clock
{
    std::uint32_t predictionTick = 100u;
};

struct Tier
{
    std::int32_t clientEffectiveInputDelayTicks = 4;
};

struct Snapshot
{
    Clock clock;
    Tier tier;
};

struct Captures
{
    std::map<std::uint32_t, PlayerInput> byTick;
    const PlayerInput* at(std::uint32_t tick) const
    {
        const auto it = byTick.find(tick);
        return it == byTick.end() ? nullptr : &it->second;
    }
};

struct Entry
{
    RelayedInputArrivalRing relayedInputArrivals;
    RelayedReadObservationRing relayedReadObservations;
    Captures localCaptures;
};

struct AimOnlyInput
{
    bool live = true;
    bool hasInputComponent() const { return live; }
};

struct LiveInput : AimOnlyInput
{
    bool attackLeft = false;
    bool attackRight = false;
    PlayerInput buildLatestVisualizationInput() const { return backHeld(false); }
    bool getLeftAttack() const { return attackLeft; }
    bool getRightAttack() const { return attackRight; }
};

} // namespace
} // namespace newestInputActionsTests

TEST_CASE("NewestInputActions.TheRelayedTickIsTheTickTheSimulationServesThatInputOn", "[CharacterViz][NewestInputActions]")
{
    using namespace newestInputActionsTests;
    ResolutionRig rig;
    rig.addCharacter(kRemote);
    rig.resolution.registerRemoteCharacter<SimulatableBrawler>(kRemote);

    constexpr std::uint32_t kFirstTick = 100u;
    constexpr std::uint32_t kDelayChangeTick = 130u;
    constexpr std::uint32_t kLastTick = 170u;
    constexpr std::uint32_t kTransit = 2u;
    std::map<std::uint32_t, std::uint32_t> captureExpectedOnTick;
    unsigned int checked = 0u;

    CHECK_FALSE(rig.relayedInputAppliesAtTick().has_value());
    for (std::uint32_t tick = kFirstTick; tick <= kLastTick; ++tick)
    {
        const std::uint8_t delayTicks = tick < kDelayChangeTick ? 6u : 4u;
        const std::uint32_t captureTick = tick - kTransit;
        rig.relay(captureTick, delayTicks);
        const PlayerInput served = rig.inputOnTick(tick, kRemote);
        INFO("tick " << tick);

        const auto expected = captureExpectedOnTick.find(tick);
        if (expected != captureExpectedOnTick.end())
        {
            CHECK(captureTickOf(served) == expected->second);
            ++checked;
        }

        const std::optional<std::uint32_t> appliesAt = rig.relayedInputAppliesAtTick();
        if (tick == kFirstTick)
        {
            CHECK_FALSE(appliesAt.has_value());
            continue;
        }
        REQUIRE(appliesAt.has_value());
        CHECK(*appliesAt == captureTick + delayTicks);
        if (tick < kDelayChangeTick - delayTicks || tick >= kDelayChangeTick)
            captureExpectedOnTick[*appliesAt] = captureTick;
    }
    CHECK(checked > 50u);
}

TEST_CASE("NewestInputActions.TheRelayedTickTakesTheNewestCaptureAndTheNewestScheduledRead", "[CharacterViz][NewestInputActions]")
{
    using namespace newestInputActionsTests;
    RelayedInputArrivalRing arrivals;
    RelayedReadObservationRing reads;
    CHECK_FALSE(brawlerPresentation::relayedInputAppliesAtTickOf(arrivals, reads).has_value());
    arrivals.note(239u, 236u);
    CHECK_FALSE(brawlerPresentation::relayedInputAppliesAtTickOf(arrivals, reads).has_value());
    arrivals.note(241u, 238u);
    arrivals.note(240u, 238u);
    CHECK(brawlerPresentation::newestArrivedCaptureTickOf(arrivals) == std::optional<std::uint32_t>(241u));

    reads.note(readOn(238u, 0u, false));
    CHECK_FALSE(brawlerPresentation::relayedInputAppliesAtTickOf(arrivals, reads).has_value());
    reads.note(readOn(239u, 9u));
    reads.note(readOn(240u, 5u));
    reads.note(readOn(238u, 3u));
    CHECK(brawlerPresentation::relayedInputAppliesAtTickOf(arrivals, reads) == std::optional<std::uint32_t>(246u));
    reads.note(readOn(241u, 0u, false));
    CHECK(brawlerPresentation::relayedInputAppliesAtTickOf(arrivals, reads) == std::optional<std::uint32_t>(246u));
}

TEST_CASE("NewestInputActions.TheLiveTickIsTheTickTheDelayLineServesTheNextCaptureOn", "[CharacterViz][NewestInputActions]")
{
    using namespace newestInputActionsTests;
    for (const std::int32_t delayTicks : {0, 1, 5})
    {
        CAPTURE(delayTicks);
        ResolutionRig rig;
        rig.addCharacter(kLocal);
        rig.resolution.registerLocalCharacter<SimulatableBrawler>(kLocal,
            [](const SimulationTimeStep& step, const LocalInputCache<PlayerInput>&) { return taggedInput(step.getTick()); });
        rig.resolution.setClientEffectiveInputDelayTicks(delayTicks);
        std::map<std::uint32_t, std::uint32_t> captureExpectedOnTick;
        unsigned int checked = 0u;
        for (std::uint32_t tick = 50u; tick <= 80u; ++tick)
        {
            const PlayerInput served = rig.inputOnTick(tick, kLocal);
            const auto expected = captureExpectedOnTick.find(tick);
            if (expected != captureExpectedOnTick.end())
            {
                CHECK(captureTickOf(served) == expected->second);
                ++checked;
            }
            captureExpectedOnTick[brawlerPresentation::liveInputAppliesAtTickOf(tick, delayTicks)] = tick + 1u;
        }
        CHECK(checked >= 25u);
    }
}

TEST_CASE("NewestInputActions.ARemoteCharactersActionsAreItsRelayedInputs", "[CharacterViz][NewestInputActions]")
{
    using namespace newestInputActionsTests;
    const Snapshot snapshot;
    Entry entry;
    entry.relayedInputArrivals.note(103u, 99u);
    entry.relayedReadObservations.note(readOn(100u, 6u));
    PlayerInput relayed = simulatableBrawler::getZeroPlayerInput();
    relayed.attackRight = true;
    relayed.triggeredActionId = inputSequence::kHadoukenActionId;
    LiveInput notLive;
    notLive.live = false;
    notLive.attackLeft = true;

    const std::optional<NewestInputActions> actions
        = brawlerPresentation::newestInputActionsOf(snapshot, entry, relayed, &notLive);
    REQUIRE(actions.has_value());
    CHECK_FALSE(actions->attackLeft);
    CHECK(actions->attackRight);
    CHECK(actions->triggeredActionId == inputSequence::kHadoukenActionId);
    CHECK(actions->appliesAtTick == std::optional<std::uint32_t>(109u));

    relayed.attackLeft = true;
    relayed.attackRight = false;
    relayed.triggeredActionId = inputSequence::kNoMatch;
    const std::optional<NewestInputActions> left = brawlerPresentation::newestInputActionsOf(
        snapshot, Entry{}, relayed, static_cast<const LiveInput*>(nullptr));
    REQUIRE(left.has_value());
    CHECK(left->attackLeft);
    CHECK_FALSE(left->attackRight);
    CHECK(left->triggeredActionId == brawlerPresentation::kNoTriggeredAction);
    CHECK_FALSE(left->appliesAtTick.has_value());

    CHECK_FALSE(brawlerPresentation::newestInputActionsOf(snapshot, entry, std::nullopt, &notLive).has_value());
}

TEST_CASE("NewestInputActions.TheLocalCharactersActionsAreItsLiveButtonsAndTheMatchTheNextTickWouldMake",
    "[CharacterViz][NewestInputActions]")
{
    using namespace newestInputActionsTests;
    const Snapshot snapshot;
    Entry entry;
    for (std::uint32_t tick = 60u; tick <= snapshot.clock.predictionTick; ++tick)
        entry.localCaptures.byTick[tick] = backHeld(false);
    PlayerInput relayed = simulatableBrawler::getZeroPlayerInput();
    relayed.attackLeft = true;

    LiveInput live;
    const std::optional<NewestInputActions> released = brawlerPresentation::newestInputActionsOf(snapshot, entry, relayed, &live);
    REQUIRE(released.has_value());
    CHECK_FALSE(released->attackLeft);
    CHECK_FALSE(released->attackRight);
    CHECK(released->triggeredActionId == brawlerPresentation::kNoTriggeredAction);
    CHECK(released->appliesAtTick == std::optional<std::uint32_t>(105u));

    live.attackRight = true;
    const std::optional<NewestInputActions> pressed = brawlerPresentation::newestInputActionsOf(snapshot, entry, relayed, &live);
    REQUIRE(pressed.has_value());
    CHECK_FALSE(pressed->attackLeft);
    CHECK(pressed->attackRight);
    CHECK(pressed->triggeredActionId == inputSequence::kHadoukenActionId);

    entry.localCaptures.byTick[snapshot.clock.predictionTick] = backHeld(true);
    const std::optional<NewestInputActions> held = brawlerPresentation::newestInputActionsOf(snapshot, entry, relayed, &live);
    REQUIRE(held.has_value());
    CHECK(held->attackRight);
    CHECK(held->triggeredActionId == brawlerPresentation::kNoTriggeredAction);

    const AimOnlyInput aimOnly;
    CHECK_FALSE(brawlerPresentation::newestInputActionsOf(snapshot, entry, relayed, &aimOnly).has_value());
}

#endif // WITH_LOW_LEVEL_TESTS
