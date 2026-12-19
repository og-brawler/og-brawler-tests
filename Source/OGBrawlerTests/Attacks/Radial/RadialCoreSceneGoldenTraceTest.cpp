// SPDX-License-Identifier: BUSL-1.1
// docs/RadialCoreSceneGoldenTraceTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "../../GoldenTrace/GoldenTraceFormat.h"
#include "../../GoldenTrace/GoldenTraceScene.h"
#include "../../GoldenTrace/GoldenTraceCoreScenario.h"
#include "RadialGoldenFields.h"

#include <string_view>

#if __has_include("BrawlerJoltCoreGoldenRadial.inl") && __has_include("BrawlerJoltCoreGoldenRadialEnvelope.inl")
namespace coreSceneGoldenRadialData
{
#include "BrawlerJoltCoreGoldenRadial.inl"
#include "BrawlerJoltCoreGoldenRadialEnvelope.inl"
} // namespace coreSceneGoldenRadialData

namespace
{
inline constexpr bool kRadialRecorded = true;

goldenTrace::GoldenView recordedRadialGolden()
{
    using namespace coreSceneGoldenRadialData;
    static_assert(goldenTrace::everyFieldHasABound(goldenTraceData::kGoldenFields),
        "BrawlerJoltCoreGoldenRadial.inl: every recorded field has a bound class (a 'p' field's last name segment is position, linearVelocity "
        "or velocity, and no field is 'd')");
    return goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields, goldenTraceData::kGoldenTicks,
        goldenTraceData::kGoldenValues);
}

goldenTrace::EnvelopeView recordedRadialEnvelope()
{
    using namespace coreSceneGoldenRadialData;
    static_assert(sizeof(goldenTraceEnvelopeData::kEnvelopeTagOrder) - 1u == goldenTrace::kTagCount,
        "BrawlerJoltCoreGoldenRadialEnvelope.inl stores one envelope column per golden tag");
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

TEST_CASE("BrawlerJoltCoreSceneRadialGoldenTrace.MatchesTheRecordedRadialTrace", "[GoldenTrace]")
{
    goldenTraceScene::requireMatchesTheRecordedTrace<goldenTraceCoreScenario::Scenario, radialGolden::RadialGoldenFields>(kRadialRecorded, recordedRadialGolden(),
        recordedRadialEnvelope());
}

TEST_CASE("BrawlerJoltCoreSceneRadialGoldenTrace.RecordRadial", "[.GoldenRecord]")
{
    goldenTraceScene::recordGoldenAndEnvelope<goldenTraceCoreScenario::Scenario, radialGolden::RadialGoldenFields>("BrawlerJoltCoreGoldenRadial.inl",
        "BrawlerJoltCoreGoldenRadialEnvelope.inl", kTraceDocsPointerLine);
}

#endif
