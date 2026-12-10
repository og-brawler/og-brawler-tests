// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerJoltInteractionGoldenTraceTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "GoldenTraceFormat.h"
#include "GoldenTraceInteractionScenario.h"
#include "GoldenTraceReferenceScene.h"
#include "GoldenTraceScene.h"
#include "UnsplitGoldenRecorder.h"

#include <iterator>

#if __has_include("BrawlerJoltInteractionGolden.inl") && __has_include("BrawlerJoltInteractionGoldenEnvelope.inl")
namespace interactionGoldenData
{
#include "BrawlerJoltInteractionGolden.inl"
#include "BrawlerJoltInteractionGoldenEnvelope.inl"
} // namespace interactionGoldenData

namespace
{
inline constexpr bool kGoldenRecorded = true;

goldenTrace::GoldenView recordedGolden()
{
    using namespace interactionGoldenData;
    static_assert(goldenTrace::everyFieldHasABound(goldenTraceData::kGoldenFields),
        "BrawlerJoltInteractionGolden.inl: every recorded field has a bound class (a 'p' field's last name segment is position, linearVelocity "
        "or velocity, and no field is 'd')");
    return goldenTrace::GoldenView{ &goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
        std::size(goldenTraceData::kGoldenFields), goldenTraceData::kGoldenTicks, std::size(goldenTraceData::kGoldenTicks),
        goldenTraceData::kGoldenValues, std::size(goldenTraceData::kGoldenValues) };
}

goldenTrace::EnvelopeView recordedEnvelope()
{
    using namespace interactionGoldenData;
    static_assert(sizeof(goldenTraceEnvelopeData::kEnvelopeTagOrder) - 1u == goldenTrace::kTagCount,
        "BrawlerJoltInteractionGoldenEnvelope.inl stores one envelope column per golden tag");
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

TEST_CASE("BrawlerJoltInteractionGoldenTrace.ScriptCoversEveryTickOnce", "[GoldenTrace]")
{
    using namespace goldenTraceInteractionScenario;
    REQUIRE(goldenTraceReferenceScene::ticksNotCoveredOnce(kScript, kCharacters, kSceneTicks) == 0u);
}

TEST_CASE("BrawlerJoltInteractionGoldenTrace.MatchesTheRecordedTrace", "[GoldenTrace]")
{
    goldenTraceScene::requireMatchesTheRecordedTrace<goldenTraceInteractionScenario::Scenario, goldenTraceUnsplit::UnsplitRecorder>(kGoldenRecorded, recordedGolden(), recordedEnvelope());
}

TEST_CASE("BrawlerJoltInteractionGoldenTrace.SceneHoldsItsEvents", "[GoldenTrace]")
{
    const goldenTraceReferenceScene::Events events = goldenTraceReferenceScene::observe<goldenTraceInteractionScenario::Scenario>();
    goldenTraceReferenceScene::printEvents("interaction", events);
    CHECK(events.hadoukensRightAfterASwing >= 1u);
    CHECK(events.heldProjectilePressesDeferringAFollowUp >= 1u);
    CHECK(events.sameTickSwingAndProjectileHits >= 1u);
    CHECK(events.meleeGuardBlocks >= 1u);
    CHECK(events.projectileBlocks >= 1u);
    CHECK(events.projectileHitsOnAFlinchingTarget >= 1u);
    CHECK(events.projectileHitsTakingTheOnFlinchRow >= 1u);
}

TEST_CASE("BrawlerJoltInteractionGoldenTrace.Record", "[.GoldenRecord]")
{
    goldenTraceScene::recordGoldenAndEnvelope<goldenTraceInteractionScenario::Scenario, goldenTraceUnsplit::UnsplitRecorder>("BrawlerJoltInteractionGolden.inl", "BrawlerJoltInteractionGoldenEnvelope.inl");
    goldenTraceReferenceScene::printEvents("interaction", goldenTraceReferenceScene::observe<goldenTraceInteractionScenario::Scenario>());
}

#endif
