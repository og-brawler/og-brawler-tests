// SPDX-License-Identifier: BUSL-1.1
// docs/InteractionJoltProjectileGoldenTraceTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "../../GoldenTrace/GoldenTraceReferenceScene.h"
#include "../Projectile/GoldenTraceProjectileScenario.h"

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

#endif
