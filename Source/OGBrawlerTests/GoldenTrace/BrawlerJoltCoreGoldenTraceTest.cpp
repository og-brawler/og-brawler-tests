// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerJoltCoreGoldenTraceTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "GoldenTraceFormat.h"
#include "GoldenTraceCoreScenario.h"
#include "GoldenTraceReferenceScene.h"
#include "GoldenTraceScene.h"
#include "UnsplitGoldenRecorder.h"

#include <iterator>

#if __has_include("BrawlerJoltCoreGolden.inl") && __has_include("BrawlerJoltCoreGoldenEnvelope.inl")
namespace coreGoldenData
{
#include "BrawlerJoltCoreGolden.inl"
#include "BrawlerJoltCoreGoldenEnvelope.inl"
} // namespace coreGoldenData

namespace
{
inline constexpr bool kGoldenRecorded = true;

goldenTrace::GoldenView recordedGolden()
{
    using namespace coreGoldenData;
    static_assert(goldenTrace::everyFieldHasABound(goldenTraceData::kGoldenFields),
        "BrawlerJoltCoreGolden.inl: every recorded field has a bound class (a 'p' field's last name segment is position, linearVelocity "
        "or velocity, and no field is 'd')");
    return goldenTrace::GoldenView{ &goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
        std::size(goldenTraceData::kGoldenFields), goldenTraceData::kGoldenTicks, std::size(goldenTraceData::kGoldenTicks),
        goldenTraceData::kGoldenValues, std::size(goldenTraceData::kGoldenValues) };
}

goldenTrace::EnvelopeView recordedEnvelope()
{
    using namespace coreGoldenData;
    static_assert(sizeof(goldenTraceEnvelopeData::kEnvelopeTagOrder) - 1u == goldenTrace::kTagCount,
        "BrawlerJoltCoreGoldenEnvelope.inl stores one envelope column per golden tag");
    return goldenTrace::EnvelopeView{ &goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
        std::size(goldenTraceEnvelopeData::kEnvelopeNudges), goldenTraceEnvelopeData::kEnvelopeTicks,
        std::size(goldenTraceEnvelopeData::kEnvelopeTicks), goldenTraceEnvelopeData::kEnvelopeValues,
        std::size(goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
inline constexpr bool kGoldenRecorded = false;
goldenTrace::GoldenView recordedGolden() { return {}; }
goldenTrace::EnvelopeView recordedEnvelope() { return {}; }
} // namespace
#endif

TEST_CASE("BrawlerJoltCoreGoldenTrace.ScriptCoversEveryTickOnce", "[GoldenTrace]")
{
    using namespace goldenTraceCoreScenario;
    REQUIRE(goldenTraceReferenceScene::ticksNotCoveredOnce(kScript, kCharacters, kSceneTicks) == 0u);
}

TEST_CASE("BrawlerJoltCoreGoldenTrace.MatchesTheRecordedTrace", "[GoldenTrace]")
{
    goldenTraceScene::requireMatchesTheRecordedTrace<goldenTraceCoreScenario::Scenario, goldenTraceUnsplit::UnsplitRecorder>(kGoldenRecorded, recordedGolden(), recordedEnvelope());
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

TEST_CASE("BrawlerJoltCoreGoldenTrace.Record", "[.GoldenRecord]")
{
    goldenTraceScene::recordGoldenAndEnvelope<goldenTraceCoreScenario::Scenario, goldenTraceUnsplit::UnsplitRecorder>("BrawlerJoltCoreGolden.inl", "BrawlerJoltCoreGoldenEnvelope.inl");
    goldenTraceReferenceScene::printEvents("core", goldenTraceReferenceScene::observe<goldenTraceCoreScenario::Scenario>());
}

#endif
