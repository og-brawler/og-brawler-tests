// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

#include <cstdint>

#include "catch_amalgamated.hpp"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"

// [og-brawler-feature-separation A24c, 2026-12-10] THE PROJECTILE'S BYTES ON THE WIRE. The composite's
// size pins (`DAttack.SimulatableBrawler.WireFootprint` in SimulatableBrawlerTest.cpp, the two ring-out
// tests' and SimPayloadBuffersBrawlerTest.cpp's) add brawlerProjectileSimulation::wireSyncSize() to the
// core's kCoreBytes and spell no number; the projectile's number is pinned here, in its own folder, so a
// deliberate projectile wire change edits this file, beside the state-version bump when one is due. The
// State pin and its comment moved verbatim from WireFootprint's section 2: "here" in it means that case.
TEST_CASE("ProjectileWireSize.TheProjectileSlicesAndWireSyncSize", "[BrawlerProjectile]")
{
    // [og-brawler-feature-separation A24c] The sum of the two slices below, as the composite counts it.
    // A CHECK, first, so a slice that grows fails this pin and the slice's own REQUIRE in one run.
    CHECK(brawlerProjectileSimulation::wireSyncSize() == 131u);

    // [og-netcode-v2-field-defects task 17, 2026-09-24] THE PROJECTILE SLICE, first pinned here:
    // 4 (SIM_VECTOR count) + 3 slots x 33 B = 103 B, down from 115 B (3 x 37) when each slot
    // still carried hitRootBodyId. The per-slot footprint is pinned beside the type, in
    // BrawlerProjectileSimulationTest.cpp "BrawlerProjectile.WireFootprint".
    REQUIRE(syncSize<brawlerProjectileSimulation::State>() == 103u);

    // [og-brawler-feature-separation A24c] The InitialConditions half, pinned for the first time:
    // 4 (spawnRequestPending) + 12 (spawnPos) + 12 (spawnDir) = 28 B.
    REQUIRE(syncSize<brawlerProjectileSimulation::InitialConditions>() == 28u);
}

#endif // WITH_LOW_LEVEL_TESTS
