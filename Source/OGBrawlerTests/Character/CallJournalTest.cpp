// SPDX-License-Identifier: BUSL-1.1
// docs/CallJournalTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#if __has_include("OGSimulationJolt/JoltWorld.h")
#include "JournalingAdapter.h"
#include "JournalingScene.h"

#include <cstdint>
#include <cstdio>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#if __has_include("CallJournal.inl")
#include "CallJournal.inl"
#define OG_CALL_JOURNAL_RECORDED 1
#else
#define OG_CALL_JOURNAL_RECORDED 0
#endif

#if __has_include("CallJournalScenes.inl")
#include "CallJournalScenes.inl"
#define OG_CALL_JOURNAL_SCENES_RECORDED 1
#else
#define OG_CALL_JOURNAL_SCENES_RECORDED 0
#endif

namespace
{
namespace callJournalTest
{

using callJournal::CoreScenario;
using callJournal::FlatScenario;
using callJournal::InteractionScenario;
using callJournal::ProjectileScenario;
using callJournal::RadialScenario;
using callJournal::SlopeScenario;
using callJournal::TickPin;

inline constexpr std::uint64_t kFlatJournalHash = 0x440AE6B21A283B16ull;
inline constexpr std::size_t kFlatJournalEntries = 21940u;
inline constexpr std::uint64_t kSlopeJournalHash = 0xE232C52F46EFE79Cull;
inline constexpr std::size_t kSlopeJournalEntries = 189359u;
inline constexpr std::uint64_t kCoreJournalHash = 0xE367AFA5C8FDB65Full;
inline constexpr std::size_t kCoreJournalEntries = 15956u;
inline constexpr std::uint64_t kRadialJournalHash = 0x057AD63649F991F3ull;
inline constexpr std::size_t kRadialJournalEntries = 14962u;
inline constexpr std::uint64_t kProjectileJournalHash = 0x4D45A577602F4913ull;
inline constexpr std::size_t kProjectileJournalEntries = 12367u;
inline constexpr std::uint64_t kInteractionJournalHash = 0xF385B9F8969C64F4ull;
inline constexpr std::size_t kInteractionJournalEntries = 12524u;

constexpr std::size_t entriesOf(std::span<const TickPin> ticks)
{
    std::size_t total = 0;
    for (const TickPin& tick : ticks)
        total += tick.entries;
    return total;
}

#if OG_CALL_JOURNAL_RECORDED
static_assert(std::size(callJournalData::kFlatTicks) == FlatScenario::kScenarioTicks + 1u
        && std::size(callJournalData::kSlopeTicks) == SlopeScenario::kScenarioTicks + 1u,
    "CallJournal.inl holds one chained hash per tick, ticks 0 to the last, for each scenario");
static_assert(callJournalData::kFlatTicks[FlatScenario::kScenarioTicks].hash == kFlatJournalHash
        && entriesOf(callJournalData::kFlatTicks) == kFlatJournalEntries,
    "the flat journal's last chained hash and entry count in CallJournal.inl are the ones pinned in CallJournalTest.cpp");
static_assert(callJournalData::kSlopeTicks[SlopeScenario::kScenarioTicks].hash == kSlopeJournalHash
        && entriesOf(callJournalData::kSlopeTicks) == kSlopeJournalEntries,
    "the slope journal's last chained hash and entry count in CallJournal.inl are the ones pinned in CallJournalTest.cpp");

std::span<const TickPin> recordedFlat() { return callJournalData::kFlatTicks; }
std::span<const TickPin> recordedSlope() { return callJournalData::kSlopeTicks; }
#else
std::span<const TickPin> recordedFlat() { return {}; }
std::span<const TickPin> recordedSlope() { return {}; }
#endif

#if OG_CALL_JOURNAL_SCENES_RECORDED
static_assert(std::size(callJournalSceneData::kCoreTicks) == CoreScenario::kScenarioTicks + 1u
        && std::size(callJournalSceneData::kRadialTicks) == RadialScenario::kScenarioTicks + 1u
        && std::size(callJournalSceneData::kProjectileTicks) == ProjectileScenario::kScenarioTicks + 1u
        && std::size(callJournalSceneData::kInteractionTicks) == InteractionScenario::kScenarioTicks + 1u,
    "CallJournalScenes.inl holds one chained hash per tick, ticks 0 to the last, for each reference scene");
static_assert(callJournalSceneData::kCoreTicks[CoreScenario::kScenarioTicks].hash == kCoreJournalHash
        && entriesOf(callJournalSceneData::kCoreTicks) == kCoreJournalEntries,
    "the core scene's last chained hash and entry count in CallJournalScenes.inl are the ones pinned in CallJournalTest.cpp");
static_assert(callJournalSceneData::kRadialTicks[RadialScenario::kScenarioTicks].hash == kRadialJournalHash
        && entriesOf(callJournalSceneData::kRadialTicks) == kRadialJournalEntries,
    "the radial scene's last chained hash and entry count in CallJournalScenes.inl are the ones pinned in CallJournalTest.cpp");
static_assert(callJournalSceneData::kProjectileTicks[ProjectileScenario::kScenarioTicks].hash == kProjectileJournalHash
        && entriesOf(callJournalSceneData::kProjectileTicks) == kProjectileJournalEntries,
    "the projectile scene's last chained hash and entry count in CallJournalScenes.inl are the ones pinned in CallJournalTest.cpp");
static_assert(callJournalSceneData::kInteractionTicks[InteractionScenario::kScenarioTicks].hash == kInteractionJournalHash
        && entriesOf(callJournalSceneData::kInteractionTicks) == kInteractionJournalEntries,
    "the interaction scene's last chained hash and entry count in CallJournalScenes.inl are the ones pinned in CallJournalTest.cpp");

std::span<const TickPin> recordedCore() { return callJournalSceneData::kCoreTicks; }
std::span<const TickPin> recordedRadial() { return callJournalSceneData::kRadialTicks; }
std::span<const TickPin> recordedProjectile() { return callJournalSceneData::kProjectileTicks; }
std::span<const TickPin> recordedInteraction() { return callJournalSceneData::kInteractionTicks; }
#else
std::span<const TickPin> recordedCore() { return {}; }
std::span<const TickPin> recordedRadial() { return {}; }
std::span<const TickPin> recordedProjectile() { return {}; }
std::span<const TickPin> recordedInteraction() { return {}; }
#endif

struct JournalRun
{
    callJournal::Journal journal;
    std::vector<TickPin> ticks;
    std::size_t entries = 0;
    std::uint64_t finalHash = 0;
};

template <typename ScenarioT>
JournalRun runJournal()
{
    callJournal::Scene<ScenarioT> scene;
    for (uint32_t tick = 1u; tick <= ScenarioT::kScenarioTicks; ++tick)
        scene.step(tick);
    JournalRun run;
    run.journal = std::move(scene.journaling.journal);
    run.ticks = callJournal::tickChain(run.journal, ScenarioT::kScenarioTicks);
    run.entries = run.journal.entries().size();
    run.finalHash = run.ticks.back().hash;
    return run;
}

std::size_t chainedEntries(const JournalRun& run)
{
    std::size_t total = 0;
    for (const TickPin& tick : run.ticks)
        total += tick.entries;
    return total;
}

void requireMatchesThePin(const char* scenario, const JournalRun& run, std::span<const TickPin> pinned, std::size_t pinnedEntries,
    std::uint64_t pinnedFinalHash)
{
    std::printf("[CallJournal.run] scenario=%s ticks=%zu entries=%zu finalHash=0x%016llX\n", scenario, run.ticks.size() - 1u, run.entries,
        static_cast<unsigned long long>(run.finalHash));
    REQUIRE(chainedEntries(run) == run.entries);
    REQUIRE(run.ticks.size() == pinned.size());

    std::optional<std::size_t> firstDifferingTick;
    for (std::size_t tick = 0; tick < pinned.size() && !firstDifferingTick.has_value(); ++tick)
        if (run.ticks[tick].hash != pinned[tick].hash || run.ticks[tick].entries != pinned[tick].entries)
            firstDifferingTick = tick;

    if (firstDifferingTick.has_value())
    {
        const std::size_t tick = *firstDifferingTick;
        std::printf("[CallJournal.firstDifferingTick] scenario=%s tick=%zu expectedEntries=%u actualEntries=%u expectedHash=0x%016llX "
                    "actualHash=0x%016llX (every earlier tick equal)\n",
            scenario, tick, pinned[tick].entries, run.ticks[tick].entries, static_cast<unsigned long long>(pinned[tick].hash),
            static_cast<unsigned long long>(run.ticks[tick].hash));
        std::size_t index = 0;
        for (const callJournal::Entry& entry : run.journal.entries())
            if (entry.tick == tick)
                std::printf("[CallJournal.actualEntry] scenario=%s #%zu %s\n", scenario, index++, run.journal.describe(entry).c_str());
    }

    CHECK(!firstDifferingTick.has_value());
    CHECK(run.entries == pinnedEntries);
    CHECK(run.finalHash == pinnedFinalHash);
}

template <typename ScenarioT>
std::string firstStateDifference()
{
    std::vector<std::vector<std::uint8_t>> golden;
    {
        goldenTraceScene::Scene<ScenarioT> scene(std::nullopt, 1.f);
        golden.push_back(callJournal::stateBytesOf<goldenTraceScene::Scene<ScenarioT>, ScenarioT>(scene));
        for (uint32_t tick = 1u; tick <= ScenarioT::kScenarioTicks; ++tick)
        {
            scene.step(tick);
            golden.push_back(callJournal::stateBytesOf<goldenTraceScene::Scene<ScenarioT>, ScenarioT>(scene));
        }
    }
    callJournal::Scene<ScenarioT> scene;
    if (callJournal::stateBytesOf<callJournal::Scene<ScenarioT>, ScenarioT>(scene) != golden[0])
        return "tick=0";
    for (uint32_t tick = 1u; tick <= ScenarioT::kScenarioTicks; ++tick)
    {
        scene.step(tick);
        if (callJournal::stateBytesOf<callJournal::Scene<ScenarioT>, ScenarioT>(scene) != golden[tick])
            return "tick=" + std::to_string(tick);
    }
    return {};
}

std::string hex64(std::uint64_t value)
{
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "0x%016llXull", static_cast<unsigned long long>(value));
    return buffer;
}

std::string hex32(std::uint32_t value)
{
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "0x%08Xu", value);
    return buffer;
}

void appendLine(std::string& out, const std::string& line)
{
    out += line;
    out += "\r\n";
}

void appendChain(std::string& out, const char* name, const JournalRun& run)
{
    appendLine(out, std::string("inline constexpr callJournal::TickPin ") + name + "[] = {");
    for (const TickPin& tick : run.ticks)
        appendLine(out, "    { " + std::to_string(tick.entries) + "u, " + hex64(tick.hash) + " },");
    appendLine(out, "};");
}

std::string chainInl(const JournalRun& flat, const JournalRun& slope, const std::string& source)
{
    std::string out;
    appendLine(out, "// SPDX-License-Identifier: BUSL-1.1");
    appendLine(out, "// docs/CallJournalTest-rationale.md");
    appendLine(out, "");
    appendLine(out, "#pragma once");
    appendLine(out, "");
    appendLine(out, "namespace callJournalData");
    appendLine(out, "{");
    appendLine(out, "");
    appendLine(out, "inline constexpr const char* kSource = \"" + source + "\";");
    appendLine(out, "");
    appendChain(out, "kFlatTicks", flat);
    appendLine(out, "");
    appendChain(out, "kSlopeTicks", slope);
    appendLine(out, "");
    appendLine(out, "} // namespace callJournalData");
    return out;
}

std::string scenesChainInl(const JournalRun& core, const JournalRun& radial, const JournalRun& projectile, const JournalRun& interaction,
    const std::string& source)
{
    std::string out;
    appendLine(out, "// SPDX-License-Identifier: BUSL-1.1");
    appendLine(out, "// docs/CallJournalTest-rationale.md");
    appendLine(out, "");
    appendLine(out, "#pragma once");
    appendLine(out, "");
    appendLine(out, "namespace callJournalSceneData");
    appendLine(out, "{");
    appendLine(out, "");
    appendLine(out, "inline constexpr const char* kSource = \"" + source + "\";");
    appendLine(out, "");
    appendChain(out, "kCoreTicks", core);
    appendLine(out, "");
    appendChain(out, "kRadialTicks", radial);
    appendLine(out, "");
    appendChain(out, "kProjectileTicks", projectile);
    appendLine(out, "");
    appendChain(out, "kInteractionTicks", interaction);
    appendLine(out, "");
    appendLine(out, "} // namespace callJournalSceneData");
    return out;
}

void appendEntries(std::string& out, const char* name, const JournalRun& run)
{
    appendLine(out, std::string("inline constexpr callJournal::Entry ") + name + "Entries[] = {");
    for (const callJournal::Entry& entry : run.journal.entries())
        appendLine(out, "    { " + std::to_string(entry.tick) + "u, callJournal::Op(" + std::to_string(static_cast<unsigned>(entry.op)) + "), "
                + hex32(entry.body) + ", " + std::to_string(entry.argBegin) + "u, " + std::to_string(entry.argCount) + "u },");
    appendLine(out, "};");
    appendLine(out, std::string("inline constexpr std::uint32_t ") + name + "Args[] = {");
    std::string line = "   ";
    std::size_t column = 0;
    for (const callJournal::Entry& entry : run.journal.entries())
    {
        for (const std::uint32_t word : run.journal.argsOf(entry))
        {
            line += " " + hex32(word) + ",";
            if (++column == 8u)
            {
                appendLine(out, line);
                line = "   ";
                column = 0;
            }
        }
    }
    if (column != 0u)
        appendLine(out, line);
    appendLine(out, "};");
}

std::string entriesInl(const JournalRun& flat, const JournalRun& slope)
{
    std::string out;
    appendLine(out, "// SPDX-License-Identifier: BUSL-1.1");
    appendLine(out, "// docs/CallJournalTest-rationale.md");
    appendLine(out, "");
    appendLine(out, "#pragma once");
    appendLine(out, "");
    appendLine(out, "namespace callJournalEntryData");
    appendLine(out, "{");
    appendLine(out, "");
    appendEntries(out, "kFlat", flat);
    appendLine(out, "");
    appendEntries(out, "kSlope", slope);
    appendLine(out, "");
    appendLine(out, "} // namespace callJournalEntryData");
    return out;
}

bool sameChain(const JournalRun& first, const JournalRun& second)
{
    if (first.ticks.size() != second.ticks.size())
        return false;
    for (std::size_t tick = 0; tick < first.ticks.size(); ++tick)
        if (first.ticks[tick].hash != second.ticks[tick].hash || first.ticks[tick].entries != second.ticks[tick].entries)
            return false;
    return true;
}

} // namespace callJournalTest
} // namespace

TEST_CASE("CallJournal.FlatGoldenJournalIsPinned", "[SimulatableBrawler][CallJournal]")
{
    using namespace callJournalTest;
    REQUIRE(OG_CALL_JOURNAL_RECORDED == 1);
    requireMatchesThePin("flat", runJournal<FlatScenario>(), recordedFlat(), kFlatJournalEntries, kFlatJournalHash);
}

TEST_CASE("CallJournal.SlopeGoldenJournalIsPinned", "[SimulatableBrawler][CallJournal]")
{
    using namespace callJournalTest;
    REQUIRE(OG_CALL_JOURNAL_RECORDED == 1);
    requireMatchesThePin("slope", runJournal<SlopeScenario>(), recordedSlope(), kSlopeJournalEntries, kSlopeJournalHash);
}

TEST_CASE("CallJournal.CoreSceneJournalIsPinned", "[SimulatableBrawler][CallJournal]")
{
    using namespace callJournalTest;
    REQUIRE(OG_CALL_JOURNAL_SCENES_RECORDED == 1);
    requireMatchesThePin("core", runJournal<CoreScenario>(), recordedCore(), kCoreJournalEntries, kCoreJournalHash);
}

TEST_CASE("CallJournal.RadialSceneJournalIsPinned", "[SimulatableBrawler][CallJournal]")
{
    using namespace callJournalTest;
    REQUIRE(OG_CALL_JOURNAL_SCENES_RECORDED == 1);
    requireMatchesThePin("radial", runJournal<RadialScenario>(), recordedRadial(), kRadialJournalEntries, kRadialJournalHash);
}

TEST_CASE("CallJournal.ProjectileSceneJournalIsPinned", "[SimulatableBrawler][CallJournal]")
{
    using namespace callJournalTest;
    REQUIRE(OG_CALL_JOURNAL_SCENES_RECORDED == 1);
    requireMatchesThePin("projectile", runJournal<ProjectileScenario>(), recordedProjectile(), kProjectileJournalEntries,
        kProjectileJournalHash);
}

TEST_CASE("CallJournal.InteractionSceneJournalIsPinned", "[SimulatableBrawler][CallJournal]")
{
    using namespace callJournalTest;
    REQUIRE(OG_CALL_JOURNAL_SCENES_RECORDED == 1);
    requireMatchesThePin("interaction", runJournal<InteractionScenario>(), recordedInteraction(), kInteractionJournalEntries,
        kInteractionJournalHash);
}

TEST_CASE("CallJournal.JournalingSceneStepsAsTheReferenceScenes", "[SimulatableBrawler][CallJournal]")
{
    using namespace callJournalTest;
    const std::string core = firstStateDifference<CoreScenario>();
    const std::string radial = firstStateDifference<RadialScenario>();
    const std::string projectile = firstStateDifference<ProjectileScenario>();
    const std::string interaction = firstStateDifference<InteractionScenario>();
    std::printf("[CallJournal.sceneFidelity] coreFirstStateDifference=%s radialFirstStateDifference=%s projectileFirstStateDifference=%s "
                "interactionFirstStateDifference=%s\n",
        core.empty() ? "none" : core.c_str(), radial.empty() ? "none" : radial.c_str(), projectile.empty() ? "none" : projectile.c_str(),
        interaction.empty() ? "none" : interaction.c_str());
    CHECK(core == "");
    CHECK(radial == "");
    CHECK(projectile == "");
    CHECK(interaction == "");
}

TEST_CASE("CallJournal.JournalingSceneStepsAsTheGoldenScene", "[SimulatableBrawler][CallJournal]")
{
    using namespace callJournalTest;
    const std::string flat = firstStateDifference<FlatScenario>();
    const std::string slope = firstStateDifference<SlopeScenario>();
    std::printf("[CallJournal.sceneFidelity] flatFirstStateDifference=%s slopeFirstStateDifference=%s\n", flat.empty() ? "none" : flat.c_str(),
        slope.empty() ? "none" : slope.c_str());
    CHECK(flat == "");
    CHECK(slope == "");
}

TEST_CASE("CallJournal.Record", "[.CallJournalRecord]")
{
    using namespace callJournalTest;
    const std::optional<std::string> outDirectory = goldenTraceScene::environmentValue("OG_GOLDEN_OUT");
    REQUIRE(outDirectory.has_value());
    const std::string source = goldenTraceScene::environmentValue("OG_GOLDEN_SOURCE").value_or("unknown");

    const JournalRun flat = runJournal<FlatScenario>();
    const JournalRun slope = runJournal<SlopeScenario>();
    REQUIRE(chainedEntries(flat) == flat.entries);
    REQUIRE(chainedEntries(slope) == slope.entries);
    REQUIRE(sameChain(flat, runJournal<FlatScenario>()));
    REQUIRE(sameChain(slope, runJournal<SlopeScenario>()));

    const JournalRun core = runJournal<CoreScenario>();
    const JournalRun radial = runJournal<RadialScenario>();
    const JournalRun projectile = runJournal<ProjectileScenario>();
    const JournalRun interaction = runJournal<InteractionScenario>();
    for (const JournalRun* run : { &core, &radial, &projectile, &interaction })
        REQUIRE(chainedEntries(*run) == run->entries);
    REQUIRE(sameChain(core, runJournal<CoreScenario>()));
    REQUIRE(sameChain(radial, runJournal<RadialScenario>()));
    REQUIRE(sameChain(projectile, runJournal<ProjectileScenario>()));
    REQUIRE(sameChain(interaction, runJournal<InteractionScenario>()));

    const std::string chain = chainInl(flat, slope, source);
    const std::string entries = entriesInl(flat, slope);
    const std::string scenes = scenesChainInl(core, radial, projectile, interaction, source);
    const std::string directory = *outDirectory + "/";
    REQUIRE(goldenTraceScene::writeBytes(directory + "CallJournal.inl", chain));
    REQUIRE(goldenTraceScene::writeBytes(directory + "CallJournalEntries.inl", entries));
    REQUIRE(goldenTraceScene::writeBytes(directory + "CallJournalScenes.inl", scenes));
    std::printf("[CallJournal.record] flatEntries=%zu flatFinalHash=0x%016llX slopeEntries=%zu slopeFinalHash=0x%016llX chainInlBytes=%zu "
                "entriesInlBytes=%zu source=%s\n",
        flat.entries, static_cast<unsigned long long>(flat.finalHash), slope.entries, static_cast<unsigned long long>(slope.finalHash),
        chain.size(), entries.size(), source.c_str());
    for (const auto& [name, run] : { std::pair<const char*, const JournalRun*>{ "core", &core }, { "radial", &radial },
             { "projectile", &projectile }, { "interaction", &interaction } })
        std::printf("[CallJournal.record] scene=%s entries=%zu finalHash=0x%016llX\n", name, run->entries,
            static_cast<unsigned long long>(run->finalHash));
    std::printf("[CallJournal.record] scenesInlBytes=%zu\n", scenes.size());
}

#endif
#endif
