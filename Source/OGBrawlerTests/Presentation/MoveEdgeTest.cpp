// SPDX-License-Identifier: BUSL-1.1
// docs/MoveEdgeTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/Presentation/BrawlerPresentation.h"

#include "OGBrawler/InputMapping/BrawlerInputCollection.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGSimulation/Network/LocalInputCache.h"
#include "OGSimulation/Network/RemoteInputCache.h"
#include "OGSimulation/Network/SimPayloadBuffers.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SimulationInputResolution.h"
#include "OGSimulation/SimulationObjectStorage.h"
#include "OGSimulation/SimulationReconciliation.h"
#include "OGSimulation/SimulationTimeContext.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace moveEdgeTests
{
namespace
{

using brawlerPresentation::MoveEdge;
using brawlerPresentation::PresentationInput;
using simulatableBrawler::PlayerInput;

constexpr unsigned int kOwn = 1u;
constexpr unsigned int kRemote = 2u;
constexpr std::uint8_t kDelayTicks = 6u;

const glm::vec3 kNoMove{0.f, 0.f, 0.f};
const glm::vec3 kRight = simFrame::kRight;
const glm::vec3 kForward = simFrame::kForward;
const glm::vec3 kDiagonal = glm::normalize(simFrame::kRight + simFrame::kForward);

PlayerInput moveInput(const glm::vec3& move)
{
    PlayerInput input = simulatableBrawler::getZeroPlayerInput();
    input.aimDirection = simFrame::kForward;
    input.moveDirectionWorld = move;
    return input;
}

glm::vec2 planar(const glm::vec3& move)
{
    return brawlerPresentation::authoredPlanarOf(move);
}

std::optional<MoveEdge> edgeAt(std::uint32_t tick, const glm::vec3& lastMove)
{
    return MoveEdge{tick, planar(lastMove)};
}

struct CaptureWindow
{
    static constexpr std::size_t kWindow = 64u;
    std::map<std::uint32_t, PlayerInput> byTick;

    const PlayerInput* at(std::uint32_t tick) const
    {
        const auto it = byTick.find(tick);
        return it == byTick.end() ? nullptr : &it->second;
    }
    std::optional<std::uint32_t> newestPresentTick() const
    {
        return byTick.empty() ? std::nullopt : std::optional<std::uint32_t>(byTick.rbegin()->first);
    }
};

struct Entry
{
    CaptureWindow localCaptures;
    CaptureWindow relayedCaptures;
    RelayedInputArrivalRing relayedInputArrivals;
    RelayedReadObservationRing relayedReadObservations;
};

struct Clock
{
    std::uint32_t predictionTick = 0u;
    float stepDeltaSeconds = 1.f / 60.f;
};

struct Tier
{
    std::int32_t clientEffectiveInputDelayTicks = kDelayTicks;
};

struct Snapshot
{
    Clock clock;
    Tier tier;
};

struct Runtime
{
    using DisplayEntry = Entry;

    const simulatableBrawler::AllState* state = nullptr;
    Snapshot snapshot;
    std::optional<PlayerInput> relayed;
    Entry entry;

    std::optional<PlayerInput> getLastRelayedInput(unsigned int) const { return relayed; }
    const Entry* findDisplayEntry(unsigned int) const { return &entry; }
    const simulatableBrawler::AllState* findDisplayVizState(unsigned int) const { return state; }
    const Snapshot* getDisplaySnapshot() const { return &snapshot; }
};

struct LiveInput
{
    glm::vec3 move{0.f};
    bool bound = true;

    bool hasInputComponent() const { return bound; }
    glm::vec3 buildAimDirection() const { return simFrame::kForward; }
    PlayerInput buildLatestVisualizationInput() const { return moveInput(move); }
    bool getLeftAttack() const { return false; }
    bool getRightAttack() const { return false; }
};

struct Client
{
    SimulationObjectStorage<SimulatableBrawler> storage;
    SimulationReconciliation<SimulatableBrawler> reconciliation{storage};
    SimulationInputResolution<SimulatableBrawler> resolution{storage, reconciliation};
    LiveInput live;
    LiveInput unbound{glm::vec3(0.f), false};
    std::uint32_t displayTick = 0u;

    Client()
    {
        resolution.setNeutralInput<SimulatableBrawler>(simulatableBrawler::getZeroPlayerInput());
        for (const unsigned int id : {kOwn, kRemote})
        {
            simulatableBrawler::StaticData staticData;
            storage.add<SimulatableBrawler>(id, SimulatableBrawler(staticData));
            reconciliation.createCacheFor<SimulatableBrawler>(id);
        }
        resolution.registerLocalCharacter<SimulatableBrawler>(kOwn,
            [this](const SimulationTimeStep&, const LocalInputCache<PlayerInput>&) { return moveInput(live.move); });
        resolution.setClientEffectiveInputDelayTicks(kDelayTicks);
        resolution.registerRemoteCharacter<SimulatableBrawler>(kRemote);
    }
    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;

    void step(std::uint32_t tick, StepKind kind = StepKind::Normal)
    {
        const SimulationTimeStep timeStep(tick, false, kind);
        resolution.collectInputAll(timeStep);
        reconciliation.allocateFrontierSlotsAll(timeStep);
        reconciliation.postPredictionAll(timeStep);
        displayTick = tick;
    }

    void relay(std::uint32_t captureTick, const glm::vec3& move)
    {
        RelayRingBuffer ring;
        REQUIRE(ring.writeLatest<PlayerInput>(captureTick, kDelayTicks, moveInput(move), 1));
        resolution.ingestRelayRing<SimulatableBrawler>(kRemote, ring);
    }

    PresentationInput record(unsigned int id) const { return record(id, id == kOwn ? &live : &unbound); }

    PresentationInput record(unsigned int id, const LiveInput* inputSource) const
    {
        Runtime runtime;
        runtime.state = &storage.get<SimulatableBrawler>(id).getAllState();
        runtime.snapshot.clock.predictionTick = displayTick;
        runtime.relayed = resolution.getLastRelayedInput<SimulatableBrawler>(id);
        const auto diagnostics = resolution.getDiagnostics();
        const std::uint32_t oldestLocal = displayTick >= CaptureWindow::kWindow
            ? displayTick - static_cast<std::uint32_t>(CaptureWindow::kWindow) + 1u : 0u;
        if (const auto* const captures = diagnostics.localInputCache<SimulatableBrawler>(id))
        {
            for (std::uint32_t tick = oldestLocal; tick <= displayTick; ++tick)
                if (captures->has(static_cast<std::int32_t>(tick)))
                    runtime.entry.localCaptures.byTick[tick] = captures->at(static_cast<std::int32_t>(tick));
        }
        if (const auto* const relayed = resolution.findRemoteInputCache<SimulatableBrawler>(id))
        {
            const auto resident = relayed->residentSpan();
            std::uint8_t scheduleStamp = 0u;
            for (std::uint32_t tick = resident.oldest; resident.valid && tick <= resident.newest; ++tick)
                if (PlayerInput input; tick + CaptureWindow::kWindow > resident.newest && relayed->find(tick, scheduleStamp, input))
                    runtime.entry.relayedCaptures.byTick[tick] = input;
        }
        if (const auto* const arrivals = diagnostics.relayedInputArrivals<SimulatableBrawler>(id))
            runtime.entry.relayedInputArrivals = *arrivals;
        if (const auto* const reads = diagnostics.relayedReadObservations<SimulatableBrawler>(id))
            runtime.entry.relayedReadObservations = *reads;
        const std::optional<PresentationInput> record = brawlerPresentation::presentationInputOf(
            runtime, static_cast<SimCharacterId>(id), glm::vec3(0.f), inputSource);
        REQUIRE(record.has_value());
        return *record;
    }
};

struct Witness
{
    std::optional<bool> moving;
    std::optional<std::uint32_t> changedAtTick;
    glm::vec2 lastMove{0.f, 0.f};
    unsigned int changes = 0u;

    std::optional<MoveEdge> see(const PresentationInput& record)
    {
        const glm::vec2 move = record.intent.has_value() ? record.intent->moveWorld : glm::vec2(0.f);
        const bool movingNow = move != glm::vec2(0.f);
        if (movingNow)
            lastMove = move;
        if (moving.has_value() && *moving != movingNow)
        {
            changedAtTick = record.clock.displayTick;
            ++changes;
        }
        moving = movingNow;
        return changedAtTick.has_value() ? std::optional<MoveEdge>(MoveEdge{*changedAtTick, lastMove}) : std::nullopt;
    }
};

glm::vec3 scriptedMove(std::uint32_t captureTick)
{
    if (captureTick >= 110u && captureTick < 120u)
        return kRight;
    if (captureTick >= 120u && captureTick < 130u)
        return kDiagonal;
    if (captureTick == 138u)
        return kForward;
    if (captureTick >= 150u && captureTick < 160u)
        return kForward;
    if (captureTick >= 160u && captureTick < 170u)
        return kRight;
    return kNoMove;
}

constexpr std::uint32_t kScriptFirst = 100u;
constexpr std::uint32_t kScriptLast = 185u;
constexpr unsigned int kScriptChanges = 6u;

RelayedReadObservation readOn(std::uint32_t simTick, std::uint32_t delayTicks)
{
    RelayedReadObservation read;
    read.simTick = simTick;
    read.probeTick = simTick - delayTicks;
    read.probeTickFormed = true;
    return read;
}

} // namespace
} // namespace moveEdgeTests

TEST_CASE("MoveEdge.TheOwnBrawlersEdgeIsTheTickItsLiveMoveFirstShowedOnEveryFrame", "[CharacterViz][MoveEdge]")
{
    using namespace moveEdgeTests;
    struct Step
    {
        std::uint32_t tick;
        StepKind kind;
    };
    std::vector<Step> steps;
    for (std::uint32_t tick = kScriptFirst; tick <= kScriptLast; ++tick)
    {
        if (tick == 149u)
            continue;
        steps.push_back({tick, tick == 150u ? StepKind::Skip : StepKind::Normal});
        if (tick == 129u)
            steps.push_back({tick, StepKind::Stall});
    }

    Client client;
    Witness witness;
    for (std::size_t index = 0u; index + 1u < steps.size(); ++index)
    {
        client.live.move = scriptedMove(steps[index].kind == StepKind::Stall ? steps[index].tick + 1u : steps[index].tick);
        client.step(steps[index].tick, steps[index].kind);
        std::uint32_t nextCapture = steps[index + 1u].tick;
        if (steps[index + 1u].kind == StepKind::Stall)
            ++nextCapture;
        client.live.move = scriptedMove(nextCapture);
        const PresentationInput record = client.record(kOwn);
        INFO("display tick " << client.displayTick << ", edge at " << (record.moveEdge ? record.moveEdge->atTick : 0u));
        CHECK(record.moveEdge == witness.see(record));
        CHECK(client.record(kOwn).moveEdge == record.moveEdge);
        if (client.displayTick == 109u)
            CHECK(record.moveEdge == edgeAt(109u, kRight));
        if (client.displayTick == 135u)
            CHECK(record.moveEdge == edgeAt(129u, kDiagonal));
        if (client.displayTick == 155u)
            CHECK(record.moveEdge == edgeAt(148u, kForward));
    }
    CHECK(witness.changes == kScriptChanges);
}

TEST_CASE("MoveEdge.ARemoteBrawlersEdgeIsTheTickItsRelayedMoveFirstShowedOnEveryFrame", "[CharacterViz][MoveEdge]")
{
    using namespace moveEdgeTests;
    for (const std::int32_t captureLead : {-9, -3, 0, 2})
    {
        CAPTURE(captureLead);
        const auto newestRelayedOn = [captureLead](std::uint32_t tick)
        { return static_cast<std::uint32_t>(static_cast<std::int32_t>(tick) + captureLead); };
        Client client;
        Witness witness;
        for (std::uint32_t tick = kScriptFirst; tick <= kScriptLast; ++tick)
        {
            client.relay(newestRelayedOn(tick), scriptedMove(newestRelayedOn(tick)));
            client.step(tick);
            const PresentationInput record = client.record(kRemote);
            INFO("display tick " << tick << ", edge at " << (record.moveEdge ? record.moveEdge->atTick : 0u));
            CHECK(record.moveEdge == witness.see(record));
            CHECK(client.record(kRemote).moveEdge == record.moveEdge);
            CHECK(client.record(kRemote, nullptr).moveEdge == record.moveEdge);
            if (newestRelayedOn(tick) == 110u)
                CHECK(record.moveEdge == edgeAt(tick, kRight));
            if (newestRelayedOn(tick) == 135u)
                CHECK(record.moveEdge == edgeAt(tick - 5u, kDiagonal));
        }
        CHECK(witness.changes == kScriptChanges);
    }
}

TEST_CASE("MoveEdge.AChangeBetweenTwoMovesIsNoEdgeButIsTheLastMove", "[CharacterViz][MoveEdge]")
{
    using namespace moveEdgeTests;
    const auto moveAt = [](std::uint32_t captureTick)
    { return captureTick < 105u ? kNoMove : captureTick < 110u ? kRight : captureTick < 115u ? kDiagonal : kNoMove; };
    Client client;
    for (std::uint32_t tick = 100u; tick <= 120u; ++tick)
    {
        client.relay(tick, moveAt(tick));
        client.live.move = moveAt(tick);
        client.step(tick);
        client.live.move = moveAt(tick + 1u);
        const std::optional<MoveEdge> own = client.record(kOwn).moveEdge;
        const std::optional<MoveEdge> remote = client.record(kRemote).moveEdge;
        INFO("display tick " << tick);
        CHECK(own == (tick < 104u ? std::nullopt : tick < 109u ? edgeAt(104u, kRight)
                : tick < 114u ? edgeAt(104u, kDiagonal) : edgeAt(114u, kDiagonal)));
        CHECK(remote == (tick < 105u ? std::nullopt : tick < 110u ? edgeAt(105u, kRight)
                : tick < 115u ? edgeAt(105u, kDiagonal) : edgeAt(115u, kDiagonal)));
    }
}

TEST_CASE("MoveEdge.AHistoryWithoutAChangeHasNoEdge", "[CharacterViz][MoveEdge]")
{
    using namespace moveEdgeTests;
    {
        Client cold;
        CHECK_FALSE(cold.record(kRemote).moveEdge.has_value());
        cold.live.move = kRight;
        CHECK_FALSE(cold.record(kOwn).moveEdge.has_value());
    }
    for (const glm::vec3& held : {kNoMove, kRight})
    {
        CAPTURE(held.x);
        Client client;
        client.live.move = held;
        for (std::uint32_t tick = 100u; tick <= 180u; ++tick)
        {
            client.relay(tick, held);
            client.step(tick);
            CHECK_FALSE(client.record(kOwn).moveEdge.has_value());
            CHECK_FALSE(client.record(kRemote).moveEdge.has_value());
        }
    }

    constexpr std::uint32_t kRelease = 110u;
    constexpr std::uint32_t kLastWithTheMove = kRelease - 1u + static_cast<std::uint32_t>(CaptureWindow::kWindow) - 1u;
    Client released;
    for (std::uint32_t tick = 100u; tick <= kLastWithTheMove + 5u; ++tick)
    {
        const glm::vec3 move = tick < kRelease ? kRight : kNoMove;
        released.relay(tick, move);
        released.live.move = move;
        released.step(tick);
        if (tick < kRelease)
            continue;
        INFO("display tick " << tick);
        CHECK(released.record(kOwn).moveEdge == (tick <= kLastWithTheMove ? edgeAt(kRelease - 1u, kRight) : std::nullopt));
        CHECK(released.record(kRemote).moveEdge == (tick <= kLastWithTheMove ? edgeAt(kRelease, kRight) : std::nullopt));
    }
}

TEST_CASE("MoveEdge.AResimulationLeavesTheFramesEdgeAsItWas", "[CharacterViz][MoveEdge]")
{
    using namespace moveEdgeTests;
    Client client;
    unsigned int compared = 0u;
    for (std::uint32_t tick = kScriptFirst; tick <= kScriptLast; ++tick)
    {
        client.relay(tick - 3u, scriptedMove(tick - 3u));
        client.live.move = scriptedMove(tick);
        client.step(tick);
        client.live.move = scriptedMove(tick + 1u);
        if (tick < kScriptFirst + 12u)
            continue;
        const std::optional<MoveEdge> own = client.record(kOwn).moveEdge;
        const std::optional<MoveEdge> remote = client.record(kRemote).moveEdge;
        for (std::uint32_t resimulated = tick - 10u; resimulated <= tick; ++resimulated)
            client.resolution.collectResimInputAll(resimulated);
        INFO("display tick " << tick);
        CHECK(client.record(kOwn).moveEdge == own);
        CHECK(client.record(kRemote).moveEdge == remote);
        compared += own.has_value() && remote.has_value() ? 1u : 0u;
    }
    CHECK(compared > 60u);
}

TEST_CASE("MoveEdge.ALateOrRepeatedCaptureCountsFromTheFrameThatFirstShowedTheMove", "[CharacterViz][MoveEdge]")
{
    using namespace moveEdgeTests;
    constexpr std::uint32_t kPress = 105u;
    Client client;
    for (std::uint32_t tick = 100u; tick <= 107u; ++tick)
    {
        client.relay(tick - 3u, kNoMove);
        client.step(tick);
    }
    CHECK_FALSE(client.record(kRemote).moveEdge.has_value());

    SECTION("the capture that made the change arrives eight ticks after it was taken")
    {
        for (std::uint32_t tick = 108u; tick <= 112u; ++tick)
            client.step(tick);
        CHECK_FALSE(client.record(kRemote).moveEdge.has_value());
        client.relay(kPress, kRight);
        client.step(113u);
        CHECK(client.record(kRemote).moveEdge == edgeAt(113u, kRight));
        client.step(114u);
        CHECK(client.record(kRemote).moveEdge == edgeAt(113u, kRight));
    }
    SECTION("it arrives twice")
    {
        client.relay(kPress, kRight);
        client.step(108u);
        client.relay(kPress + 1u, kRight);
        client.step(109u);
        client.relay(kPress, kRight);
        client.relay(kPress + 1u, kRight);
        client.step(110u);
        CHECK(client.record(kRemote).moveEdge == edgeAt(108u, kRight));
    }
    SECTION("it arrives after a newer capture that already showed the move")
    {
        client.relay(kPress + 1u, kRight);
        client.step(108u);
        CHECK(client.record(kRemote).intent->moveWorld == planar(kRight));
        CHECK(client.record(kRemote).moveEdge == edgeAt(108u, kRight));
        client.step(109u);
        client.relay(kPress, kRight);
        client.step(110u);
        CHECK(client.record(kRemote).moveEdge == edgeAt(108u, kRight));
    }
    SECTION("it arrives after a newer capture that already showed the move, and the capture between them is lost")
    {
        client.relay(kPress + 2u, kRight);
        client.step(108u);
        client.relay(kPress, kRight);
        client.step(109u);
        CHECK(client.record(kRemote).moveEdge == edgeAt(108u, kRight));
    }
    SECTION("the last move before a release arrives after the release")
    {
        client.relay(kPress, kRight);
        client.step(108u);
        client.relay(kPress + 2u, kNoMove);
        client.step(109u);
        CHECK(client.record(kRemote).moveEdge == edgeAt(109u, kRight));
        client.relay(kPress + 1u, kDiagonal);
        client.step(110u);
        CHECK(client.record(kRemote).moveEdge == edgeAt(109u, kDiagonal));
    }
}

TEST_CASE("MoveEdge.ACaptureWithoutAUsableArrivalIsDatedByTheTickItApplies", "[CharacterViz][MoveEdge]")
{
    using namespace moveEdgeTests;
    CaptureWindow captures;
    captures.byTick[104u] = moveInput(kNoMove);
    captures.byTick[105u] = moveInput(kRight);
    RelayedReadObservationRing reads;
    const auto edgeOn = [&](const RelayedInputArrivalRing& arrivals, std::uint32_t displayTick)
    { return brawlerPresentation::relayedMoveEdgeOf(captures, arrivals, reads, displayTick); };

    const RelayedInputArrivalRing none;
    CHECK_FALSE(edgeOn(none, 120u).has_value());
    reads.note(readOn(109u, 6u));
    CHECK(edgeOn(none, 120u) == edgeAt(111u, kRight));
    CHECK(edgeOn(none, 111u) == edgeAt(111u, kRight));
    CHECK(edgeOn(none, 110u) == edgeAt(110u, kRight));

    RelayedInputArrivalRing arrived;
    arrived.note(105u, 107u);
    CHECK(edgeOn(arrived, 120u) == edgeAt(108u, kRight));
    CHECK(edgeOn(arrived, 107u) == edgeAt(107u, kRight));

    RelayedInputArrivalRing beforeTheClockWentBack;
    beforeTheClockWentBack.note(105u, 300u);
    CHECK(edgeOn(beforeTheClockWentBack, 120u) == edgeAt(111u, kRight));
}

TEST_CASE("MoveEdge.AStickInsideItsDeadZoneIsNoMove", "[CharacterViz][MoveEdge]")
{
    using namespace moveEdgeTests;
    const dInput::stickRouting::RoutingSettings settings = brawlerInputCollection::loadRoutingSettings();
    REQUIRE(settings.moveDeadzone > 0.f);
    const auto moveOf = [&settings](float stickLength)
    {
        brawlerInputCollection::BrawlerInputSample sample;
        sample.hasInputComponent = true;
        sample.mouseAim = simFrame::kForward;
        sample.leftStick = glm::vec2(stickLength, 0.f);
        return planar(brawlerInputCollection::buildLatestVisualizationInput(sample, settings).moveDirectionWorld);
    };
    CHECK(moveOf(settings.moveDeadzone * 0.99f) == glm::vec2(0.f, 0.f));
    CHECK(glm::length(moveOf(settings.moveDeadzone * 1.01f)) == Catch::Approx(1.f).margin(1e-5f));
    CHECK_FALSE(brawlerPresentation::isMoving(moveOf(settings.moveDeadzone * 0.99f)));
    CHECK(brawlerPresentation::isMoving(moveOf(settings.moveDeadzone * 1.01f)));
}

#endif // WITH_LOW_LEVEL_TESTS
