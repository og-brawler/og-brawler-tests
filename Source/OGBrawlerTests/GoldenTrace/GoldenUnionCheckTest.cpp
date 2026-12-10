// SPDX-License-Identifier: BUSL-1.1
// docs/GoldenUnionCheckTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "CoreGoldenFields.h"
#include "GoldenTraceCoreScenario.h"
#include "GoldenTraceFormat.h"
#include "GoldenTraceInteractionScenario.h"
#include "GoldenTraceProjectileScenario.h"
#include "GoldenTraceRadialScenario.h"
#include "GoldenTraceScenario.h"
#include "GoldenTraceScene.h"
#include "GoldenTraceSlopeScenario.h"

#include "../Attacks/Projectile/ProjectileGoldenFields.h"
#include "../Attacks/Radial/RadialGoldenFields.h"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

#if __has_include("BrawlerJoltGolden.inl")
namespace unionFlatData
{
#include "BrawlerJoltGolden.inl"
} // namespace unionFlatData
namespace
{
inline constexpr bool kFlatStored = true;
goldenTrace::GoldenView storedFlat()
{
    using namespace unionFlatData::goldenTraceData;
    return goldenTrace::GoldenView{ &kGoldenHeader, kGoldenFields, std::size(kGoldenFields), kGoldenTicks, std::size(kGoldenTicks),
        kGoldenValues, std::size(kGoldenValues) };
}
} // namespace
#else
namespace
{
inline constexpr bool kFlatStored = false;
goldenTrace::GoldenView storedFlat() { return {}; }
} // namespace
#endif

#if __has_include("BrawlerJoltSlopeGolden.inl")
namespace unionSlopeData
{
#include "BrawlerJoltSlopeGolden.inl"
} // namespace unionSlopeData
namespace
{
inline constexpr bool kSlopeStored = true;
goldenTrace::GoldenView storedSlope()
{
    using namespace unionSlopeData::goldenTraceData;
    return goldenTrace::GoldenView{ &kGoldenHeader, kGoldenFields, std::size(kGoldenFields), kGoldenTicks, std::size(kGoldenTicks),
        kGoldenValues, std::size(kGoldenValues) };
}
} // namespace
#else
namespace
{
inline constexpr bool kSlopeStored = false;
goldenTrace::GoldenView storedSlope() { return {}; }
} // namespace
#endif

#if __has_include("BrawlerJoltCoreGolden.inl")
namespace unionCoreData
{
#include "BrawlerJoltCoreGolden.inl"
} // namespace unionCoreData
namespace
{
inline constexpr bool kCoreStored = true;
goldenTrace::GoldenView storedCore()
{
    using namespace unionCoreData::goldenTraceData;
    return goldenTrace::GoldenView{ &kGoldenHeader, kGoldenFields, std::size(kGoldenFields), kGoldenTicks, std::size(kGoldenTicks),
        kGoldenValues, std::size(kGoldenValues) };
}
} // namespace
#else
namespace
{
inline constexpr bool kCoreStored = false;
goldenTrace::GoldenView storedCore() { return {}; }
} // namespace
#endif

#if __has_include("BrawlerJoltRadialGolden.inl")
namespace unionRadialData
{
#include "BrawlerJoltRadialGolden.inl"
} // namespace unionRadialData
namespace
{
inline constexpr bool kRadialStored = true;
goldenTrace::GoldenView storedRadial()
{
    using namespace unionRadialData::goldenTraceData;
    return goldenTrace::GoldenView{ &kGoldenHeader, kGoldenFields, std::size(kGoldenFields), kGoldenTicks, std::size(kGoldenTicks),
        kGoldenValues, std::size(kGoldenValues) };
}
} // namespace
#else
namespace
{
inline constexpr bool kRadialStored = false;
goldenTrace::GoldenView storedRadial() { return {}; }
} // namespace
#endif

#if __has_include("BrawlerJoltProjectileGolden.inl")
namespace unionProjectileData
{
#include "BrawlerJoltProjectileGolden.inl"
} // namespace unionProjectileData
namespace
{
inline constexpr bool kProjectileStored = true;
goldenTrace::GoldenView storedProjectile()
{
    using namespace unionProjectileData::goldenTraceData;
    return goldenTrace::GoldenView{ &kGoldenHeader, kGoldenFields, std::size(kGoldenFields), kGoldenTicks, std::size(kGoldenTicks),
        kGoldenValues, std::size(kGoldenValues) };
}
} // namespace
#else
namespace
{
inline constexpr bool kProjectileStored = false;
goldenTrace::GoldenView storedProjectile() { return {}; }
} // namespace
#endif

#if __has_include("BrawlerJoltInteractionGolden.inl")
namespace unionInteractionData
{
#include "BrawlerJoltInteractionGolden.inl"
} // namespace unionInteractionData
namespace
{
inline constexpr bool kInteractionStored = true;
goldenTrace::GoldenView storedInteraction()
{
    using namespace unionInteractionData::goldenTraceData;
    return goldenTrace::GoldenView{ &kGoldenHeader, kGoldenFields, std::size(kGoldenFields), kGoldenTicks, std::size(kGoldenTicks),
        kGoldenValues, std::size(kGoldenValues) };
}
} // namespace
#else
namespace
{
inline constexpr bool kInteractionStored = false;
goldenTrace::GoldenView storedInteraction() { return {}; }
} // namespace
#endif

namespace
{

struct FlatScenario
{
    static constexpr const char* kGenerator = "GoldenUnionCheck.Flat";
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

static_assert(goldenTraceScene::Scenario<FlatScenario>, "the union check's flat scenario is a goldenTraceScene scenario");

std::string unsplitBodyName(const std::string& storedName)
{
    std::string mapped;
    std::size_t begin = 0;
    while (begin <= storedName.size())
    {
        const std::size_t end = std::min(storedName.find('.', begin), storedName.size());
        const std::string segment = storedName.substr(begin, end - begin);
        const bool indexedBody = segment.size() > 4u && segment.compare(0, 4, "body") == 0
            && std::all_of(segment.begin() + 4, segment.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; });
        mapped += indexedBody ? std::string("body") : segment;
        if (end == storedName.size())
            break;
        mapped += '.';
        begin = end + 1;
    }
    return mapped;
}

std::string joined(const std::vector<std::string>& names)
{
    std::string text;
    for (const std::string& name : names)
        text += (text.empty() ? "" : ", ") + name;
    return text;
}

struct UnionReport
{
    std::vector<std::string> unmappedStored;
    std::vector<std::string> unmappedLive;
    std::vector<std::string> repeatedLive;
    std::vector<std::string> shapeMismatches;
    bool ticksEqual = false;
    std::size_t storedFields = 0;
    std::size_t liveFields = 0;
    std::size_t samples = 0;
    std::size_t valuesCompared = 0;
    std::size_t differingValues = 0;
    std::size_t negativeZeroOnlyValues = 0;
    std::string firstDifference;
};

UnionReport compareByName(const goldenTrace::GoldenView& stored, const goldenTrace::Trace& live)
{
    UnionReport report;
    report.storedFields = stored.fieldCount;
    report.liveFields = live.fields.size();
    report.samples = live.ticks.size();
    report.ticksEqual = stored.tickCount == live.ticks.size() && std::equal(live.ticks.begin(), live.ticks.end(), stored.ticks);

    std::unordered_map<std::string, std::size_t> liveIndexByName;
    for (std::size_t index = 0; index < live.fields.size(); ++index)
        if (!liveIndexByName.emplace(live.fields[index].name, index).second)
            report.repeatedLive.push_back(live.fields[index].name);

    struct Pair
    {
        std::size_t storedField;
        uint32_t storedOffset;
        std::size_t liveField;
    };
    std::vector<Pair> pairs;
    std::vector<std::size_t> storedFieldsOfLive(live.fields.size(), 0u);
    uint32_t storedOffset = 0;
    for (std::size_t field = 0; field < stored.fieldCount; ++field)
    {
        const goldenTrace::FieldRecord& record = stored.fields[field];
        const auto found = liveIndexByName.find(unsplitBodyName(record.name));
        if (found == liveIndexByName.end())
            report.unmappedStored.push_back(record.name);
        else
        {
            const goldenTrace::FieldSpec& spec = live.fields[found->second];
            if (goldenTrace::tagLetter(spec.tag) != record.tag || spec.components != record.components)
                report.shapeMismatches.push_back(std::string(record.name) + " -> " + spec.name);
            else
                pairs.push_back(Pair{ field, storedOffset, found->second });
            ++storedFieldsOfLive[found->second];
        }
        storedOffset += record.components;
    }
    for (std::size_t index = 0; index < live.fields.size(); ++index)
    {
        if (storedFieldsOfLive[index] == 0u)
            report.unmappedLive.push_back(live.fields[index].name);
        else if (storedFieldsOfLive[index] > 1u)
            report.repeatedLive.push_back(live.fields[index].name + " (mapped by " + std::to_string(storedFieldsOfLive[index]) + " stored fields)");
    }

    if (!report.ticksEqual || storedOffset * std::size_t(stored.tickCount) != stored.valueCount)
        return report;
    for (std::size_t sample = 0; sample < live.ticks.size(); ++sample)
    {
        const double* storedSample = stored.values + sample * storedOffset;
        const double* liveSample = live.sample(sample);
        for (const Pair& pair : pairs)
        {
            const goldenTrace::FieldSpec& spec = live.fields[pair.liveField];
            for (uint32_t component = 0; component < spec.components; ++component)
            {
                const double expected = storedSample[pair.storedOffset + component];
                const double actual = liveSample[spec.offset + component];
                ++report.valuesCompared;
                if (std::bit_cast<uint64_t>(expected) == std::bit_cast<uint64_t>(actual))
                    continue;
                ++report.differingValues;
                const bool negativeZeroOnly = goldenTrace::sameBitsOrBothZero(expected, actual);
                report.negativeZeroOnlyValues += negativeZeroOnly ? 1u : 0u;
                if (report.firstDifference.empty())
                    report.firstDifference = "tick " + std::to_string(live.ticks[sample]) + " field '" + stored.fields[pair.storedField].name
                        + "' (live '" + spec.name + "') component " + std::to_string(component) + ": stored "
                        + goldenTrace::formatDouble(expected) + " live " + goldenTrace::formatDouble(actual)
                        + (negativeZeroOnly ? " (a negative-zero difference)" : "");
            }
        }
    }
    return report;
}

template <goldenTraceScene::Scenario ScenarioT>
void requireTheOwnersRecordTheStoredTrace(const char* scene, bool stored, const goldenTrace::GoldenView& golden)
{
    INFO("scene " << scene);
    CHECK(stored);
    if (!stored)
        return;
    const goldenTrace::Trace live = goldenTraceScene::runScenario<ScenarioT, goldenTraceCore::CoreGoldenFields,
        radialGolden::RadialGoldenFields, projectileGolden::ProjectileGoldenFields>();
    const UnionReport report = compareByName(golden, live);
    std::printf("[GoldenUnion] scene=%s storedFields=%zu liveFields=%zu samples=%zu valuesCompared=%zu differingValues=%zu "
                "negativeZeroOnly=%zu\n",
        scene, report.storedFields, report.liveFields, report.samples, report.valuesCompared, report.differingValues,
        report.negativeZeroOnlyValues);
    if (!report.firstDifference.empty())
        std::printf("[GoldenUnion.firstDifference] scene=%s %s\n", scene, report.firstDifference.c_str());

    CHECK(joined(report.unmappedStored) == "");
    CHECK(joined(report.unmappedLive) == "");
    CHECK(joined(report.repeatedLive) == "");
    CHECK(joined(report.shapeMismatches) == "");
    CHECK(report.ticksEqual);
    CHECK(report.firstDifference == "");
    CHECK(report.negativeZeroOnlyValues == 0u);
    CHECK(report.differingValues == 0u);
    CHECK(report.valuesCompared == golden.valueCount);
}

} // namespace

TEST_CASE("GoldenUnionCheck.Flat", "[GoldenTrace]")
{
    requireTheOwnersRecordTheStoredTrace<FlatScenario>("flat", kFlatStored, storedFlat());
}

TEST_CASE("GoldenUnionCheck.Slope", "[GoldenTrace]")
{
    requireTheOwnersRecordTheStoredTrace<goldenTraceSlopeScenario::Scenario>("slope", kSlopeStored, storedSlope());
}

TEST_CASE("GoldenUnionCheck.Core", "[GoldenTrace]")
{
    requireTheOwnersRecordTheStoredTrace<goldenTraceCoreScenario::Scenario>("core", kCoreStored, storedCore());
}

TEST_CASE("GoldenUnionCheck.Radial", "[GoldenTrace]")
{
    requireTheOwnersRecordTheStoredTrace<goldenTraceRadialScenario::Scenario>("radial", kRadialStored, storedRadial());
}

TEST_CASE("GoldenUnionCheck.Projectile", "[GoldenTrace]")
{
    requireTheOwnersRecordTheStoredTrace<goldenTraceProjectileScenario::Scenario>("projectile", kProjectileStored, storedProjectile());
}

TEST_CASE("GoldenUnionCheck.Interaction", "[GoldenTrace]")
{
    requireTheOwnersRecordTheStoredTrace<goldenTraceInteractionScenario::Scenario>("interaction", kInteractionStored, storedInteraction());
}

#endif
