// SPDX-License-Identifier: BUSL-1.1
// docs/InteractionJoltRadialGoldenTraceTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "../../GoldenTrace/GoldenTraceReferenceScene.h"
#include "../Radial/GoldenTraceRadialScenario.h"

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

#endif
