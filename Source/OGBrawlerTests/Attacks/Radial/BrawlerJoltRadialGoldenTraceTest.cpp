// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerJoltRadialGoldenTraceTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "../../GoldenTrace/GoldenTraceFormat.h"
#include "../../GoldenTrace/GoldenTraceReferenceScene.h"
#include "../../GoldenTrace/GoldenTraceScene.h"
#include "GoldenTraceRadialScenario.h"
#include "../../GoldenTrace/CoreGoldenFields.h"
#include "RadialGoldenFields.h"

#include <string_view>

#if __has_include("BrawlerJoltRadialGoldenCore.inl") && __has_include("BrawlerJoltRadialGoldenCoreEnvelope.inl")
namespace radialGoldenCoreData
{
#include "BrawlerJoltRadialGoldenCore.inl"
#include "BrawlerJoltRadialGoldenCoreEnvelope.inl"
} // namespace radialGoldenCoreData

namespace
{
inline constexpr bool kCoreRecorded = true;

goldenTrace::GoldenView recordedCoreGolden()
{
    using namespace radialGoldenCoreData;
    static_assert(goldenTrace::everyFieldHasABound(goldenTraceData::kGoldenFields),
        "BrawlerJoltRadialGoldenCore.inl: every recorded field has a bound class (a 'p' field's last name segment is position, linearVelocity "
        "or velocity, and no field is 'd')");
    return goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields, goldenTraceData::kGoldenTicks,
        goldenTraceData::kGoldenValues);
}

goldenTrace::EnvelopeView recordedCoreEnvelope()
{
    using namespace radialGoldenCoreData;
    static_assert(sizeof(goldenTraceEnvelopeData::kEnvelopeTagOrder) - 1u == goldenTrace::kTagCount,
        "BrawlerJoltRadialGoldenCoreEnvelope.inl stores one envelope column per golden tag");
    return goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
        goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues);
}
} // namespace
#else
namespace
{
inline constexpr bool kCoreRecorded = false;
goldenTrace::GoldenView recordedCoreGolden() { return {}; }
goldenTrace::EnvelopeView recordedCoreEnvelope() { return {}; }
} // namespace
#endif

#if __has_include("BrawlerJoltRadialGoldenRadial.inl") && __has_include("BrawlerJoltRadialGoldenRadialEnvelope.inl")
namespace radialGoldenRadialData
{
#include "BrawlerJoltRadialGoldenRadial.inl"
#include "BrawlerJoltRadialGoldenRadialEnvelope.inl"
} // namespace radialGoldenRadialData

namespace
{
inline constexpr bool kRadialRecorded = true;

goldenTrace::GoldenView recordedRadialGolden()
{
    using namespace radialGoldenRadialData;
    static_assert(goldenTrace::everyFieldHasABound(goldenTraceData::kGoldenFields),
        "BrawlerJoltRadialGoldenRadial.inl: every recorded field has a bound class (a 'p' field's last name segment is position, linearVelocity "
        "or velocity, and no field is 'd')");
    return goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields, goldenTraceData::kGoldenTicks,
        goldenTraceData::kGoldenValues);
}

goldenTrace::EnvelopeView recordedRadialEnvelope()
{
    using namespace radialGoldenRadialData;
    static_assert(sizeof(goldenTraceEnvelopeData::kEnvelopeTagOrder) - 1u == goldenTrace::kTagCount,
        "BrawlerJoltRadialGoldenRadialEnvelope.inl stores one envelope column per golden tag");
    return goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
        goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues);
}
} // namespace
#else
namespace
{
inline constexpr bool kRadialRecorded = false;
goldenTrace::GoldenView recordedRadialGolden() { return {}; }
goldenTrace::EnvelopeView recordedRadialEnvelope() { return {}; }
} // namespace
#endif

namespace
{
inline constexpr std::string_view kTraceDocsPointerLine = "// ../../GoldenTrace/docs/GoldenTraceFormat-rationale.md";
} // namespace

TEST_CASE("BrawlerJoltRadialGoldenTrace.ScriptCoversEveryTickOnce", "[GoldenTrace]")
{
    using namespace goldenTraceRadialScenario;
    REQUIRE(goldenTraceReferenceScene::ticksNotCoveredOnce(kScript, kCharacters, kSceneTicks) == 0u);
}

TEST_CASE("BrawlerJoltRadialGoldenTrace.MatchesTheRecordedCoreTrace", "[GoldenTrace]")
{
    goldenTraceScene::requireMatchesTheRecordedTrace<goldenTraceRadialScenario::Scenario, goldenTraceCore::CoreGoldenFields>(kCoreRecorded, recordedCoreGolden(),
        recordedCoreEnvelope());
}

TEST_CASE("BrawlerJoltRadialGoldenTrace.MatchesTheRecordedRadialTrace", "[GoldenTrace]")
{
    goldenTraceScene::requireMatchesTheRecordedTrace<goldenTraceRadialScenario::Scenario, radialGolden::RadialGoldenFields>(kRadialRecorded, recordedRadialGolden(),
        recordedRadialEnvelope());
}

TEST_CASE("BrawlerJoltRadialGoldenTrace.RecordCore", "[.GoldenRecord]")
{
    goldenTraceScene::recordGoldenAndEnvelope<goldenTraceRadialScenario::Scenario, goldenTraceCore::CoreGoldenFields>("BrawlerJoltRadialGoldenCore.inl",
        "BrawlerJoltRadialGoldenCoreEnvelope.inl", kTraceDocsPointerLine);
    goldenTraceReferenceScene::printEvents("radial", goldenTraceReferenceScene::observe<goldenTraceRadialScenario::Scenario>());
}

TEST_CASE("BrawlerJoltRadialGoldenTrace.RecordRadial", "[.GoldenRecord]")
{
    goldenTraceScene::recordGoldenAndEnvelope<goldenTraceRadialScenario::Scenario, radialGolden::RadialGoldenFields>("BrawlerJoltRadialGoldenRadial.inl",
        "BrawlerJoltRadialGoldenRadialEnvelope.inl", kTraceDocsPointerLine);
    goldenTraceReferenceScene::printEvents("radial", goldenTraceReferenceScene::observe<goldenTraceRadialScenario::Scenario>());
}

#endif
