// SPDX-License-Identifier: BUSL-1.1
// docs/InteractionProjectileSceneGoldenTraceTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "../../GoldenTrace/GoldenTraceFormat.h"
#include "../../GoldenTrace/GoldenTraceScene.h"
#include "../Projectile/GoldenTraceProjectileScenario.h"
#include "../Radial/RadialGoldenFields.h"

#include <string_view>

#if __has_include("BrawlerJoltProjectileGoldenRadial.inl") && __has_include("BrawlerJoltProjectileGoldenRadialEnvelope.inl")
namespace projectileSceneGoldenRadialData
{
#include "BrawlerJoltProjectileGoldenRadial.inl"
#include "BrawlerJoltProjectileGoldenRadialEnvelope.inl"
} // namespace projectileSceneGoldenRadialData

namespace
{
inline constexpr bool kRadialRecorded = true;

goldenTrace::GoldenView recordedRadialGolden()
{
    using namespace projectileSceneGoldenRadialData;
    static_assert(goldenTrace::everyFieldHasABound(goldenTraceData::kGoldenFields),
        "BrawlerJoltProjectileGoldenRadial.inl: every recorded field has a bound class (a 'p' field's last name segment is position, linearVelocity "
        "or velocity, and no field is 'd')");
    return goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields, goldenTraceData::kGoldenTicks,
        goldenTraceData::kGoldenValues);
}

goldenTrace::EnvelopeView recordedRadialEnvelope()
{
    using namespace projectileSceneGoldenRadialData;
    static_assert(sizeof(goldenTraceEnvelopeData::kEnvelopeTagOrder) - 1u == goldenTrace::kTagCount,
        "BrawlerJoltProjectileGoldenRadialEnvelope.inl stores one envelope column per golden tag");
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

TEST_CASE("BrawlerJoltProjectileSceneRadialGoldenTrace.MatchesTheRecordedRadialTrace", "[GoldenTrace]")
{
    goldenTraceScene::requireMatchesTheRecordedTrace<goldenTraceProjectileScenario::Scenario, radialGolden::RadialGoldenFields>(kRadialRecorded, recordedRadialGolden(),
        recordedRadialEnvelope());
}

TEST_CASE("BrawlerJoltProjectileSceneRadialGoldenTrace.RecordRadial", "[.GoldenRecord]")
{
    goldenTraceScene::recordGoldenAndEnvelope<goldenTraceProjectileScenario::Scenario, radialGolden::RadialGoldenFields>("BrawlerJoltProjectileGoldenRadial.inl",
        "BrawlerJoltProjectileGoldenRadialEnvelope.inl", kTraceDocsPointerLine);
}

#endif
