// SPDX-License-Identifier: BUSL-1.1
// docs/CompositeByteOracleTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "../BrawlerSimulationMocks.h"
#if __has_include("OGSimulationJolt/JoltWorld.h")
#include "../GoldenTrace/GoldenTraceScenario.h"
#include "../GoldenTrace/GoldenTraceScene.h"
#include "../GoldenTrace/GoldenTraceSlopeScenario.h"
#include "../Attacks/Interaction/InteractionGoldenTraceScenario.h"
#include "../Attacks/Interaction/InteractionGoldenTraceSlopeScenario.h"
#endif

#include "OGBrawler/Attacks/Radial/DAttackDirectionClassifier.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/Attack/AttackId.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGSimulation/BodyId.h"
#include "OGSimulation/CorrectionStateBufferCodec.h"
#include "OGSimulation/Network/SimPayloadBuffers.h"
#include "OGSimulation/SimulationComposite.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SimulationTimeContext.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <vector>

namespace
{
namespace compositeByteOracle
{

struct ByteSink
{
    std::vector<std::uint8_t> bytes;

    template <typename T>
    void writeToBuffer(std::uint32_t offset, const T& value)
    {
        if (bytes.size() < offset + sizeof(T))
            bytes.resize(offset + sizeof(T), 0xCDu);
        std::memcpy(bytes.data() + offset, &value, sizeof(T));
    }

    template <typename T>
    T readFromBuffer(std::uint32_t offset) const
    {
        T value;
        std::memcpy(&value, bytes.data() + offset, sizeof(T));
        return value;
    }
};

std::vector<std::uint8_t> wireBytesOf(const simulatableBrawler::State& state)
{
    ByteSink sink;
    const std::uint32_t written = writeCompositeToSyncedBuffer(state, sink, 0u);
    sink.bytes.resize(written);
    return sink.bytes;
}

struct Fnv1a64
{
    std::uint64_t value = 0xCBF29CE484222325ull;

    void add(const std::uint8_t* data, std::size_t size)
    {
        for (std::size_t index = 0; index < size; ++index)
        {
            value ^= data[index];
            value *= 0x00000100000001B3ull;
        }
    }

    void add(std::uint32_t word)
    {
        const std::uint8_t bytes[4] = { static_cast<std::uint8_t>(word), static_cast<std::uint8_t>(word >> 8),
            static_cast<std::uint8_t>(word >> 16), static_cast<std::uint8_t>(word >> 24) };
        add(bytes, sizeof(bytes));
    }
};

#if __has_include("OGSimulationJolt/JoltWorld.h")
struct Checkpoint
{
    std::uint32_t tick;
    std::uint64_t hash;
};

inline constexpr std::uint32_t kCheckpointEveryTicks = 100u;

struct FlatScenario
{
    static constexpr const char* kGenerator = "CompositeByteOracle.Flat";
    static constexpr float kDtSeconds = goldenTraceScenario::kDtSeconds;
    static constexpr uint32_t kScenarioTicks = goldenTraceScenario::kScenarioTicks;

    static bool isSampleTick(uint32_t tick) { return goldenTraceScenario::isSampleTick(tick); }
    static StaticWorldDescription statics() { return goldenTraceScenario::arenaStatics(); }
    static simulatableBrawler::StaticData staticData(float gravityScale) { return goldenTraceScenario::scenarioStaticData(gravityScale); }
    static simulatableBrawler::PlayerInput inputAt(unsigned int characterId, uint32_t tick)
    {
        return goldenTraceScenario::inputAt(characterId, tick);
    }

    static constexpr goldenTraceScene::Character kCharacters[] = {
        { goldenTraceScenario::kCharacterA, goldenTraceScenario::kSlotA, "A.", goldenTraceScenario::kSpawnA },
        { goldenTraceScenario::kCharacterB, goldenTraceScenario::kSlotB, "B.", goldenTraceScenario::kSpawnB } };
    static constexpr goldenTraceScene::SpawnPoint kSpawnTable[] = { { goldenTraceScenario::kSlotA, goldenTraceScenario::kSpawnA },
        { goldenTraceScenario::kSlotB, goldenTraceScenario::kRespawnB } };

    static std::span<const goldenTraceScene::Character> characters() { return kCharacters; }
    static std::span<const goldenTraceScene::SpawnPoint> spawnTable() { return kSpawnTable; }
    static std::span<const goldenTraceScene::Teleport> teleports() { return {}; }
};

static_assert(goldenTraceScene::Scenario<FlatScenario>, "the byte oracle's flat scenario is a goldenTraceScene scenario");

using SlopeScenario = goldenTraceSlopeScenario::Scenario;

struct OracleRun
{
    std::vector<Checkpoint> checkpoints;
    std::uint64_t finalHash = 0;
    std::uint32_t ticks = 0;
    std::size_t bytesPerTick = 0;
};

template <typename ScenarioT>
void hashTick(Fnv1a64& hash, const goldenTraceScene::Scene<ScenarioT>& scene, uint32_t tick, std::size_t& bytesThisTick)
{
    hash.add(tick);
    bytesThisTick = 0;
    for (const goldenTraceScene::Character& character : ScenarioT::characters())
    {
        const std::vector<std::uint8_t> bytes = wireBytesOf(scene.storage.template get<SimulatableBrawler>(character.id).getAllState().getState());
        hash.add(character.id);
        hash.add(static_cast<std::uint32_t>(bytes.size()));
        hash.add(bytes.data(), bytes.size());
        bytesThisTick += bytes.size();
    }
}

template <typename ScenarioT>
OracleRun runOracle()
{
    OracleRun run;
    Fnv1a64 hash;
    goldenTraceScene::Scene<ScenarioT> scene(std::nullopt, 1.f);
    std::size_t bytesThisTick = 0;
    hashTick(hash, scene, 0u, bytesThisTick);
    run.bytesPerTick = bytesThisTick;
    for (uint32_t tick = 1u; tick <= ScenarioT::kScenarioTicks; ++tick)
    {
        scene.step(tick);
        hashTick(hash, scene, tick, bytesThisTick);
        REQUIRE(bytesThisTick == run.bytesPerTick);
        if (tick % kCheckpointEveryTicks == 0u || tick == ScenarioT::kScenarioTicks)
            run.checkpoints.push_back(Checkpoint{ tick, hash.value });
    }
    run.finalHash = hash.value;
    run.ticks = ScenarioT::kScenarioTicks;
    return run;
}

void printTable(const char* scenario, const OracleRun& run)
{
    std::printf("[CompositeByteOracle.run] scenario=%s ticks=%u bytesPerTick=%zu finalHash=0x%016llX\n", scenario, run.ticks,
        run.bytesPerTick, static_cast<unsigned long long>(run.finalHash));
    std::printf("[CompositeByteOracle.table] scenario=%s {", scenario);
    for (const Checkpoint& checkpoint : run.checkpoints)
        std::printf(" { %uu, 0x%016llXull },", checkpoint.tick, static_cast<unsigned long long>(checkpoint.hash));
    std::printf(" }\n");
}

void requireMatchesThePin(const char* scenario, const OracleRun& run, std::span<const Checkpoint> pinned, std::size_t pinnedBytesPerTick)
{
    printTable(scenario, run);
    REQUIRE(run.bytesPerTick == pinnedBytesPerTick);
    REQUIRE(run.checkpoints.size() == pinned.size());
    for (std::size_t index = 0; index < pinned.size(); ++index)
    {
        INFO("scenario=" << scenario << " checkpoint tick=" << pinned[index].tick << " previous checkpoint tick="
                         << (index == 0 ? 0u : pinned[index - 1].tick));
        REQUIRE(run.checkpoints[index].tick == pinned[index].tick);
        REQUIRE(run.checkpoints[index].hash == pinned[index].hash);
    }
}

inline constexpr std::size_t kFlatBytesPerTick = 692u;
inline constexpr Checkpoint kFlatPin[] = { { 100u, 0x969C219ECFBB7675ull }, { 200u, 0xBF64F9FF5D0268C4ull },
    { 300u, 0x541701D61488AF9Dull }, { 400u, 0x813DA9BC0060BDF7ull }, { 500u, 0x9EC1089F68F7F6CAull },
    { 600u, 0x07DE68D47B7CB15Eull } };
inline constexpr std::size_t kSlopeBytesPerTick = 2422u;
inline constexpr Checkpoint kSlopePin[] = { { 100u, 0x5950CD679B430C06ull }, { 200u, 0xFBD89C28A6274EE5ull },
    { 300u, 0xBE9F77F11A04A260ull }, { 400u, 0x83EAD574E337639Aull }, { 500u, 0x8EDA806DD3984AFCull },
    { 600u, 0xF0B3EEE254C14900ull }, { 700u, 0x299280E1AC5F4441ull }, { 800u, 0x8D12BAE050EE8278ull },
    { 900u, 0xEB1B5EA8E463265Dull }, { 1000u, 0x1619C2217BE978D3ull }, { 1100u, 0xA9E059BE568A1BAFull },
    { 1200u, 0x70F9C77ADBE21ACFull }, { 1300u, 0x13EDC771938E0B93ull }, { 1400u, 0x09D4C3E9740E91D3ull },
    { 1480u, 0x4CF41CEFBC7A1CE0ull } };
#endif

namespace replay
{

inline constexpr float kDt = 1.f / 60.f;
inline constexpr std::uint32_t kSwingPressTick = 3u;
inline constexpr std::uint32_t kCorrectionTick = 12u;
inline constexpr std::uint32_t kHadoukenTick = 50u;
inline constexpr std::uint32_t kSecondSwingPressTick = 100u;
inline constexpr std::uint32_t kLastReplayedTick = 140u;

struct Peer
{
    simulatableBrawler::StaticData staticData;
    SimulatableBrawler character;
    brawlerTestMocks::MockPhysicsAdapter phys{ 8u };
    brawlerTestMocks::MockSpatialQueryAdapter query;

    Peer()
        : character(staticData)
    {
        const BodyId capsule{ 5u };
        std::uint32_t nextBody = 0u;
        character.editPhysicsComposite().forEach([&](auto& decl)
        {
            using D = std::decay_t<decltype(decl)>;
            decl.bindings.ownBodyId = BodyId{ nextBody++ };
            decl.bindings.parentBodyId = capsule;
            decl.bindings.attachmentOffset = D::attachmentOffset(D::staticDataOf(staticData));
        });
        character.setCharacterBindings({ capsule });
    }

    void tick(std::uint32_t t, const simulatableBrawler::PlayerInput& input)
    {
        character.integrate(SimulationTimeStep(t, false, StepKind::Normal, kDt), input, phys, query, staticData);
    }

    const simulatableBrawler::State& state() const { return character.getAllState().getState(); }
    simulatableBrawler::State& editState() { return character.editAllState().editState(); }
};

simulatableBrawler::PlayerInput inputAt(std::uint32_t tick)
{
    simulatableBrawler::PlayerInput input = simulatableBrawler::getZeroPlayerInput();
    input.aimDirection = simFrame::kForward;
    if (tick >= kSwingPressTick && tick < kSwingPressTick + 2u)
    {
        input.attackRight = true;
        input.moveStick = glm::vec2(0.f, 1.f);
        input.moveDirectionWorld = simFrame::kRight;
    }
    if (tick == kHadoukenTick)
        input.triggeredActionId = inputSequence::kHadoukenActionId;
    if (tick >= kSecondSwingPressTick && tick < kSecondSwingPressTick + 2u)
        input.attackLeft = true;
    return input;
}

simulatableBrawler::State adoptOverTheWire(const simulatableBrawler::State& authority, std::uint32_t tick)
{
    ByteSink buffer;
    buffer.bytes.assign(CorrectionStateBuffer::kBufferBytes, 0xCDu);
    correctionStateBuffer::write(buffer, authority, tick, kNoInputCaptureTick);
    simulatableBrawler::State adopted;
    std::uint32_t appliedCaptureTick = 0u;
    const std::uint32_t readTick = correctionStateBuffer::readInto(buffer, adopted, appliedCaptureTick);
    REQUIRE(readTick == tick);
    REQUIRE(appliedCaptureTick == kNoInputCaptureTick);
    return adopted;
}

void mispredictEveryAttackSlice(simulatableBrawler::State& state)
{
    auto& machine = state.edit<dAttackMachineSimulation::State>();
    machine.m_currentState = DAttackState::HitFlinch;
    machine.m_timeInCurrentState = 0.125f;
    machine.m_activeAttackSequence = InvalidAttackSequenceId;
    machine.m_queuedAttackSequence = 3u;
    machine.m_hitReaction = HitReactionKind::Knockback;
    machine.m_flinchDuration = 0.75f;
    machine.m_attackEndTick = 999u;

    auto& radialIc = state.edit<dAttackRadialSimulation::InitialConditions>();
    radialIc.initialAimAngle = 1.25f;
    radialIc.initialAimRotationAxis = simFrame::kRight;
    radialIc.activeAttackSequence = 2u;

    auto& radial = state.edit<dAttackRadialSimulation::State>();
    radial.attackTimer = 0.5f;
    radial.currenSequenceId = 2u;
    radial.bodyState.position = glm::vec3(3.f, 4.f, 5.f);
    radial.hitTargets[0] = static_cast<SimCharacterId>(7u);

    auto& projectileIc = state.edit<brawlerProjectileSimulation::InitialConditions>();
    projectileIc.spawnRequestPending = 1u;
    projectileIc.spawnPos = glm::vec3(1.f, 2.f, 3.f);
    projectileIc.spawnDir = simFrame::kRight;

    auto& projectiles = state.edit<brawlerProjectileSimulation::State>();
    projectiles.slots[1].spawnTick = 5u;
    projectiles.slots[1].spawnPos = glm::vec3(-1.f, 0.f, 2.f);
    projectiles.slots[1].spawnDir = simFrame::kForward;
}

} // namespace replay

} // namespace compositeByteOracle
} // namespace

#if __has_include("OGSimulationJolt/JoltWorld.h")
TEST_CASE("DAttack.CompositeByteOracle.FlatGoldenStateBytesArePinned", "[SimulatableBrawler][ByteOracle]")
{
    using namespace compositeByteOracle;
    const OracleRun run = runOracle<FlatScenario>();
    requireMatchesThePin("flat", run, kFlatPin, kFlatBytesPerTick);
}

TEST_CASE("DAttack.CompositeByteOracle.SlopeGoldenStateBytesArePinned", "[SimulatableBrawler][ByteOracle]")
{
    using namespace compositeByteOracle;
    const OracleRun run = runOracle<SlopeScenario>();
    requireMatchesThePin("slope", run, kSlopePin, kSlopeBytesPerTick);
}
#endif

TEST_CASE("DAttack.CompositeByteOracle.ReplayWithASwingAndAHadoukenIsBitEqual", "[SimulatableBrawler][ByteOracle]")
{
    using namespace compositeByteOracle;
    using namespace compositeByteOracle::replay;

    Peer authority;
    Peer client;
    for (std::uint32_t t = 1u; t <= kCorrectionTick; ++t)
    {
        authority.tick(t, inputAt(t));
        client.tick(t, inputAt(t));
    }
    REQUIRE(wireBytesOf(client.state()) == wireBytesOf(authority.state()));

    const simulatableBrawler::State authoritySlot = authority.state();
    const auto& machineAtCorrection = authoritySlot.get<dAttackMachineSimulation::State>();
    REQUIRE(machineAtCorrection.m_currentState == DAttackState::Attacking);
    REQUIRE(isRealAttackSequence(machineAtCorrection.m_activeAttackSequence));

    mispredictEveryAttackSlice(client.editState());
    REQUIRE_FALSE(client.state().isSimilarTo(authoritySlot));

    client.editState() = adoptOverTheWire(authoritySlot, kCorrectionTick);
    REQUIRE(wireBytesOf(client.state()) == wireBytesOf(authoritySlot));
    client.character.firstResimStep(client.phys, 0);

    std::uint32_t swingStartsReplayed = 0u;
    std::uint32_t hadoukensReplayed = 0u;
    std::uint32_t projectileSpawnsReplayed = 0u;
    std::uint32_t firstDifferingTick = 0u;
    for (std::uint32_t t = kCorrectionTick + 1u; t <= kLastReplayedTick; ++t)
    {
        const dAttackMachineSimulation::State before = authority.state().get<dAttackMachineSimulation::State>();
        authority.tick(t, inputAt(t));
        client.tick(t, inputAt(t));
        const dAttackMachineSimulation::State& after = authority.state().get<dAttackMachineSimulation::State>();
        if (before.m_currentState != DAttackState::Attacking && after.m_currentState == DAttackState::Attacking)
        {
            swingStartsReplayed += isRealAttackSequence(after.m_activeAttackSequence) ? 1u : 0u;
            hadoukensReplayed += after.m_activeAttackSequence == kHadoukenSequenceSentinel ? 1u : 0u;
        }
        for (const auto& slot : authority.state().get<brawlerProjectileSimulation::State>().slots)
            projectileSpawnsReplayed += slot.spawnTick == t ? 1u : 0u;
        if (firstDifferingTick == 0u && wireBytesOf(client.state()) != wireBytesOf(authority.state()))
            firstDifferingTick = t;
    }

    std::printf("[CompositeByteOracle.replay] correctionTick=%u lastReplayedTick=%u swingStarts=%u hadoukens=%u projectileSpawns=%u "
                "firstDifferingTick=%u\n",
        kCorrectionTick, kLastReplayedTick, swingStartsReplayed, hadoukensReplayed, projectileSpawnsReplayed, firstDifferingTick);
    REQUIRE(swingStartsReplayed >= 1u);
    REQUIRE(hadoukensReplayed >= 1u);
    REQUIRE(projectileSpawnsReplayed >= 1u);
    REQUIRE(firstDifferingTick == 0u);
    REQUIRE(wireBytesOf(client.state()) == wireBytesOf(authority.state()));
}

#endif
