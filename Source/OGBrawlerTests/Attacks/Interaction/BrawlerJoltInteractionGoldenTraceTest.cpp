// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerJoltInteractionGoldenTraceTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "../../GoldenTrace/GoldenTraceFormat.h"
#include "../../GoldenTrace/GoldenTraceReferenceScene.h"
#include "../../GoldenTrace/GoldenTraceScene.h"
#include "GoldenTraceInteractionScenario.h"
#include "../../GoldenTrace/CoreGoldenFields.h"
#include "../Radial/RadialGoldenFields.h"
#include "../Projectile/ProjectileGoldenFields.h"

#include <string_view>

#if __has_include("BrawlerJoltInteractionGoldenCore.inl") && __has_include("BrawlerJoltInteractionGoldenCoreEnvelope.inl")
namespace interactionGoldenCoreData
{
#include "BrawlerJoltInteractionGoldenCore.inl"
#include "BrawlerJoltInteractionGoldenCoreEnvelope.inl"
} // namespace interactionGoldenCoreData

namespace
{
inline constexpr bool kCoreRecorded = true;

goldenTrace::GoldenView recordedCoreGolden()
{
    using namespace interactionGoldenCoreData;
    static_assert(goldenTrace::everyFieldHasABound(goldenTraceData::kGoldenFields),
        "BrawlerJoltInteractionGoldenCore.inl: every recorded field has a bound class (a 'p' field's last name segment is position, linearVelocity "
        "or velocity, and no field is 'd')");
    return goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields, goldenTraceData::kGoldenTicks,
        goldenTraceData::kGoldenValues);
}

goldenTrace::EnvelopeView recordedCoreEnvelope()
{
    using namespace interactionGoldenCoreData;
    static_assert(sizeof(goldenTraceEnvelopeData::kEnvelopeTagOrder) - 1u == goldenTrace::kTagCount,
        "BrawlerJoltInteractionGoldenCoreEnvelope.inl stores one envelope column per golden tag");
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

#if __has_include("BrawlerJoltInteractionGoldenRadial.inl") && __has_include("BrawlerJoltInteractionGoldenRadialEnvelope.inl")
namespace interactionGoldenRadialData
{
#include "BrawlerJoltInteractionGoldenRadial.inl"
#include "BrawlerJoltInteractionGoldenRadialEnvelope.inl"
} // namespace interactionGoldenRadialData

namespace
{
inline constexpr bool kRadialRecorded = true;

goldenTrace::GoldenView recordedRadialGolden()
{
    using namespace interactionGoldenRadialData;
    static_assert(goldenTrace::everyFieldHasABound(goldenTraceData::kGoldenFields),
        "BrawlerJoltInteractionGoldenRadial.inl: every recorded field has a bound class (a 'p' field's last name segment is position, linearVelocity "
        "or velocity, and no field is 'd')");
    return goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields, goldenTraceData::kGoldenTicks,
        goldenTraceData::kGoldenValues);
}

goldenTrace::EnvelopeView recordedRadialEnvelope()
{
    using namespace interactionGoldenRadialData;
    static_assert(sizeof(goldenTraceEnvelopeData::kEnvelopeTagOrder) - 1u == goldenTrace::kTagCount,
        "BrawlerJoltInteractionGoldenRadialEnvelope.inl stores one envelope column per golden tag");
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

#if __has_include("BrawlerJoltInteractionGoldenProjectile.inl") && __has_include("BrawlerJoltInteractionGoldenProjectileEnvelope.inl")
namespace interactionGoldenProjectileData
{
#include "BrawlerJoltInteractionGoldenProjectile.inl"
#include "BrawlerJoltInteractionGoldenProjectileEnvelope.inl"
} // namespace interactionGoldenProjectileData

namespace
{
inline constexpr bool kProjectileRecorded = true;

goldenTrace::GoldenView recordedProjectileGolden()
{
    using namespace interactionGoldenProjectileData;
    static_assert(goldenTrace::everyFieldHasABound(goldenTraceData::kGoldenFields),
        "BrawlerJoltInteractionGoldenProjectile.inl: every recorded field has a bound class (a 'p' field's last name segment is position, linearVelocity "
        "or velocity, and no field is 'd')");
    return goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields, goldenTraceData::kGoldenTicks,
        goldenTraceData::kGoldenValues);
}

goldenTrace::EnvelopeView recordedProjectileEnvelope()
{
    using namespace interactionGoldenProjectileData;
    static_assert(sizeof(goldenTraceEnvelopeData::kEnvelopeTagOrder) - 1u == goldenTrace::kTagCount,
        "BrawlerJoltInteractionGoldenProjectileEnvelope.inl stores one envelope column per golden tag");
    return goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
        goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues);
}
} // namespace
#else
namespace
{
inline constexpr bool kProjectileRecorded = false;
goldenTrace::GoldenView recordedProjectileGolden() { return {}; }
goldenTrace::EnvelopeView recordedProjectileEnvelope() { return {}; }
} // namespace
#endif

namespace
{
inline constexpr std::string_view kTraceDocsPointerLine = "// ../../GoldenTrace/docs/GoldenTraceFormat-rationale.md";
} // namespace

TEST_CASE("BrawlerJoltInteractionGoldenTrace.ScriptCoversEveryTickOnce", "[GoldenTrace]")
{
    using namespace goldenTraceInteractionScenario;
    REQUIRE(goldenTraceReferenceScene::ticksNotCoveredOnce(kScript, kCharacters, kSceneTicks) == 0u);
}

TEST_CASE("BrawlerJoltInteractionGoldenTrace.MatchesTheRecordedCoreTrace", "[GoldenTrace]")
{
    goldenTraceScene::requireMatchesTheRecordedTrace<goldenTraceInteractionScenario::Scenario, goldenTraceCore::CoreGoldenFields>(kCoreRecorded, recordedCoreGolden(),
        recordedCoreEnvelope());
}

TEST_CASE("BrawlerJoltInteractionGoldenTrace.MatchesTheRecordedRadialTrace", "[GoldenTrace]")
{
    goldenTraceScene::requireMatchesTheRecordedTrace<goldenTraceInteractionScenario::Scenario, radialGolden::RadialGoldenFields>(kRadialRecorded, recordedRadialGolden(),
        recordedRadialEnvelope());
}

TEST_CASE("BrawlerJoltInteractionGoldenTrace.MatchesTheRecordedProjectileTrace", "[GoldenTrace]")
{
    goldenTraceScene::requireMatchesTheRecordedTrace<goldenTraceInteractionScenario::Scenario, projectileGolden::ProjectileGoldenFields>(kProjectileRecorded, recordedProjectileGolden(),
        recordedProjectileEnvelope());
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

TEST_CASE("BrawlerJoltInteractionGoldenTrace.RecordCore", "[.GoldenRecord]")
{
    goldenTraceScene::recordGoldenAndEnvelope<goldenTraceInteractionScenario::Scenario, goldenTraceCore::CoreGoldenFields>("BrawlerJoltInteractionGoldenCore.inl",
        "BrawlerJoltInteractionGoldenCoreEnvelope.inl", kTraceDocsPointerLine);
    goldenTraceReferenceScene::printEvents("interaction", goldenTraceReferenceScene::observe<goldenTraceInteractionScenario::Scenario>());
}

TEST_CASE("BrawlerJoltInteractionGoldenTrace.RecordRadial", "[.GoldenRecord]")
{
    goldenTraceScene::recordGoldenAndEnvelope<goldenTraceInteractionScenario::Scenario, radialGolden::RadialGoldenFields>("BrawlerJoltInteractionGoldenRadial.inl",
        "BrawlerJoltInteractionGoldenRadialEnvelope.inl", kTraceDocsPointerLine);
    goldenTraceReferenceScene::printEvents("interaction", goldenTraceReferenceScene::observe<goldenTraceInteractionScenario::Scenario>());
}

TEST_CASE("BrawlerJoltInteractionGoldenTrace.RecordProjectile", "[.GoldenRecord]")
{
    goldenTraceScene::recordGoldenAndEnvelope<goldenTraceInteractionScenario::Scenario, projectileGolden::ProjectileGoldenFields>("BrawlerJoltInteractionGoldenProjectile.inl",
        "BrawlerJoltInteractionGoldenProjectileEnvelope.inl", kTraceDocsPointerLine);
    goldenTraceReferenceScene::printEvents("interaction", goldenTraceReferenceScene::observe<goldenTraceInteractionScenario::Scenario>());
}

#endif
