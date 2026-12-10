// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerJoltCoreGoldenTraceTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "CoreGoldenFields.h"
#include "GoldenTraceCoreScenario.h"
#include "GoldenTraceFormat.h"
#include "GoldenTraceReferenceScene.h"
#include "GoldenTraceScene.h"

#include <string_view>

#if __has_include("BrawlerJoltCoreGoldenCore.inl") && __has_include("BrawlerJoltCoreGoldenCoreEnvelope.inl")
namespace coreGoldenCoreData
{
#include "BrawlerJoltCoreGoldenCore.inl"
#include "BrawlerJoltCoreGoldenCoreEnvelope.inl"
} // namespace coreGoldenCoreData

namespace
{
inline constexpr bool kCoreRecorded = true;

goldenTrace::GoldenView recordedCoreGolden()
{
    using namespace coreGoldenCoreData;
    static_assert(goldenTrace::everyFieldHasABound(goldenTraceData::kGoldenFields),
        "BrawlerJoltCoreGoldenCore.inl: every recorded field has a bound class (a 'p' field's last name segment is position, linearVelocity "
        "or velocity, and no field is 'd')");
    return goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields, goldenTraceData::kGoldenTicks,
        goldenTraceData::kGoldenValues);
}

goldenTrace::EnvelopeView recordedCoreEnvelope()
{
    using namespace coreGoldenCoreData;
    static_assert(sizeof(goldenTraceEnvelopeData::kEnvelopeTagOrder) - 1u == goldenTrace::kTagCount,
        "BrawlerJoltCoreGoldenCoreEnvelope.inl stores one envelope column per golden tag");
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

TEST_CASE("BrawlerJoltCoreGoldenTrace.ScriptCoversEveryTickOnce", "[GoldenTrace]")
{
    using namespace goldenTraceCoreScenario;
    REQUIRE(goldenTraceReferenceScene::ticksNotCoveredOnce(kScript, kCharacters, kSceneTicks) == 0u);
}

TEST_CASE("BrawlerJoltCoreGoldenTrace.MatchesTheRecordedCoreTrace", "[GoldenTrace]")
{
    goldenTraceScene::requireMatchesTheRecordedTrace<goldenTraceCoreScenario::Scenario, goldenTraceCore::CoreGoldenFields>(kCoreRecorded, recordedCoreGolden(),
        recordedCoreEnvelope());
}

TEST_CASE("BrawlerJoltCoreGoldenTrace.SceneHoldsItsEvents", "[GoldenTrace]")
{
    const goldenTraceReferenceScene::Events events = goldenTraceReferenceScene::observe<goldenTraceCoreScenario::Scenario>();
    goldenTraceReferenceScene::printEvents("core", events);
    CHECK(events.floorWalkTicks > 0u);
    CHECK(events.rampTicks > 0u);
    CHECK(events.plateauTicks > 0u);
    CHECK(events.frozenTicks > 0u);
    CHECK(events.deaths >= 1u);
    CHECK(events.respawns >= 1u);
    CHECK(events.attackButtonTicks == 0u);
    CHECK(events.actionIdTicks == 0u);
    CHECK(events.heldProjectilePressTicks == 0u);
    CHECK(events.swingStartsTotal() == 0u);
    CHECK(events.hadoukenLaunches == 0u);
}

TEST_CASE("BrawlerJoltCoreGoldenTrace.RecordCore", "[.GoldenRecord]")
{
    goldenTraceScene::recordGoldenAndEnvelope<goldenTraceCoreScenario::Scenario, goldenTraceCore::CoreGoldenFields>("BrawlerJoltCoreGoldenCore.inl",
        "BrawlerJoltCoreGoldenCoreEnvelope.inl");
    goldenTraceReferenceScene::printEvents("core", goldenTraceReferenceScene::observe<goldenTraceCoreScenario::Scenario>());
}

#endif
