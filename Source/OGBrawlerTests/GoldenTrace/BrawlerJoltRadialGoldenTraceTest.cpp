// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerJoltRadialGoldenTraceTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "GoldenTraceFormat.h"
#include "GoldenTraceRadialScenario.h"
#include "GoldenTraceReferenceScene.h"
#include "GoldenTraceScene.h"
#include "UnsplitGoldenRecorder.h"

#include <iterator>

#if __has_include("BrawlerJoltRadialGolden.inl") && __has_include("BrawlerJoltRadialGoldenEnvelope.inl")
namespace radialGoldenData
{
#include "BrawlerJoltRadialGolden.inl"
#include "BrawlerJoltRadialGoldenEnvelope.inl"
} // namespace radialGoldenData

namespace
{
inline constexpr bool kGoldenRecorded = true;

goldenTrace::GoldenView recordedGolden()
{
    using namespace radialGoldenData;
    static_assert(goldenTrace::everyFieldHasABound(goldenTraceData::kGoldenFields),
        "BrawlerJoltRadialGolden.inl: every recorded field has a bound class (a 'p' field's last name segment is position, linearVelocity "
        "or velocity, and no field is 'd')");
    return goldenTrace::GoldenView{ &goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
        std::size(goldenTraceData::kGoldenFields), goldenTraceData::kGoldenTicks, std::size(goldenTraceData::kGoldenTicks),
        goldenTraceData::kGoldenValues, std::size(goldenTraceData::kGoldenValues) };
}

goldenTrace::EnvelopeView recordedEnvelope()
{
    using namespace radialGoldenData;
    static_assert(sizeof(goldenTraceEnvelopeData::kEnvelopeTagOrder) - 1u == goldenTrace::kTagCount,
        "BrawlerJoltRadialGoldenEnvelope.inl stores one envelope column per golden tag");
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

TEST_CASE("BrawlerJoltRadialGoldenTrace.ScriptCoversEveryTickOnce", "[GoldenTrace]")
{
    using namespace goldenTraceRadialScenario;
    REQUIRE(goldenTraceReferenceScene::ticksNotCoveredOnce(kScript, kCharacters, kSceneTicks) == 0u);
}

TEST_CASE("BrawlerJoltRadialGoldenTrace.MatchesTheRecordedTrace", "[GoldenTrace]")
{
    goldenTraceScene::requireMatchesTheRecordedTrace<goldenTraceRadialScenario::Scenario, goldenTraceUnsplit::UnsplitRecorder>(kGoldenRecorded, recordedGolden(), recordedEnvelope());
}

TEST_CASE("BrawlerJoltRadialGoldenTrace.SceneHoldsItsEvents", "[GoldenTrace]")
{
    const goldenTraceReferenceScene::Events events = goldenTraceReferenceScene::observe<goldenTraceRadialScenario::Scenario>();
    goldenTraceReferenceScene::printEvents("radial", events);
    CHECK(events.swingStarts[dAttackDirection::kRightSequenceId] >= 1u);
    CHECK(events.swingStarts[dAttackDirection::kLeftSequenceId] >= 1u);
    CHECK(events.swingStarts[dAttackDirection::kForwardSequenceId] >= 1u);
    CHECK(events.followUpChains >= 1u);
    CHECK(events.dualPressRestarts + events.dualPressQueues >= 1u);
    CHECK(events.meleeHits >= 1u);
    CHECK(events.meleeGuardBlocks >= 1u);
    CHECK(events.actionIdTicks == 0u);
    CHECK(events.heldProjectilePressTicks == 0u);
    CHECK(events.hadoukenLaunches == 0u);
    CHECK(events.projectileSpawns == 0u);
}

TEST_CASE("BrawlerJoltRadialGoldenTrace.Record", "[.GoldenRecord]")
{
    goldenTraceScene::recordGoldenAndEnvelope<goldenTraceRadialScenario::Scenario, goldenTraceUnsplit::UnsplitRecorder>("BrawlerJoltRadialGolden.inl", "BrawlerJoltRadialGoldenEnvelope.inl");
    goldenTraceReferenceScene::printEvents("radial", goldenTraceReferenceScene::observe<goldenTraceRadialScenario::Scenario>());
}

#endif
