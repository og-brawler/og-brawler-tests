// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerJoltProjectileGoldenTraceTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "GoldenTraceFormat.h"
#include "GoldenTraceProjectileScenario.h"
#include "GoldenTraceReferenceScene.h"
#include "GoldenTraceScene.h"
#include "UnsplitGoldenRecorder.h"

#include <iterator>

#if __has_include("BrawlerJoltProjectileGolden.inl") && __has_include("BrawlerJoltProjectileGoldenEnvelope.inl")
namespace projectileGoldenData
{
#include "BrawlerJoltProjectileGolden.inl"
#include "BrawlerJoltProjectileGoldenEnvelope.inl"
} // namespace projectileGoldenData

namespace
{
inline constexpr bool kGoldenRecorded = true;

goldenTrace::GoldenView recordedGolden()
{
    using namespace projectileGoldenData;
    static_assert(goldenTrace::everyFieldHasABound(goldenTraceData::kGoldenFields),
        "BrawlerJoltProjectileGolden.inl: every recorded field has a bound class (a 'p' field's last name segment is position, linearVelocity "
        "or velocity, and no field is 'd')");
    return goldenTrace::GoldenView{ &goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
        std::size(goldenTraceData::kGoldenFields), goldenTraceData::kGoldenTicks, std::size(goldenTraceData::kGoldenTicks),
        goldenTraceData::kGoldenValues, std::size(goldenTraceData::kGoldenValues) };
}

goldenTrace::EnvelopeView recordedEnvelope()
{
    using namespace projectileGoldenData;
    static_assert(sizeof(goldenTraceEnvelopeData::kEnvelopeTagOrder) - 1u == goldenTrace::kTagCount,
        "BrawlerJoltProjectileGoldenEnvelope.inl stores one envelope column per golden tag");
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

TEST_CASE("BrawlerJoltProjectileGoldenTrace.ScriptCoversEveryTickOnce", "[GoldenTrace]")
{
    using namespace goldenTraceProjectileScenario;
    REQUIRE(goldenTraceReferenceScene::ticksNotCoveredOnce(kScript, kCharacters, kSceneTicks) == 0u);
}

TEST_CASE("BrawlerJoltProjectileGoldenTrace.MatchesTheRecordedTrace", "[GoldenTrace]")
{
    goldenTraceScene::requireMatchesTheRecordedTrace<goldenTraceProjectileScenario::Scenario, goldenTraceUnsplit::UnsplitRecorder>(kGoldenRecorded, recordedGolden(), recordedEnvelope());
}

TEST_CASE("BrawlerJoltProjectileGoldenTrace.SceneHoldsItsEvents", "[GoldenTrace]")
{
    const goldenTraceReferenceScene::Events events = goldenTraceReferenceScene::observe<goldenTraceProjectileScenario::Scenario>();
    goldenTraceReferenceScene::printEvents("projectile", events);
    CHECK(events.motionInputHadoukens >= 1u);
    CHECK(events.heldShortcutHadoukens >= 1u);
    CHECK(events.hadoukenRepeats >= 1u);
    CHECK(events.mostProjectilesAlive >= 3u);
    CHECK(events.projectileHits >= 1u);
    CHECK(events.projectileBlocks >= 1u);
    CHECK(events.cancelledPairs >= 1u);
    CHECK(events.swingPressTicks == 0u);
    CHECK(events.swingStartsTotal() == 0u);
}

TEST_CASE("BrawlerJoltProjectileGoldenTrace.Record", "[.GoldenRecord]")
{
    goldenTraceScene::recordGoldenAndEnvelope<goldenTraceProjectileScenario::Scenario, goldenTraceUnsplit::UnsplitRecorder>("BrawlerJoltProjectileGolden.inl", "BrawlerJoltProjectileGoldenEnvelope.inl");
    goldenTraceReferenceScene::printEvents("projectile", goldenTraceReferenceScene::observe<goldenTraceProjectileScenario::Scenario>());
}

#endif
