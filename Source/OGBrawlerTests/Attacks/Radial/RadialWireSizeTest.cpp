// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

#include <cstdint>

#include "catch_amalgamated.hpp"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"

// [og-brawler-feature-separation A24c, 2026-12-10] THE RADIAL'S BYTES ON THE WIRE. The composite's size
// pins (`DAttack.SimulatableBrawler.WireFootprint` in SimulatableBrawlerTest.cpp, the two ring-out tests'
// and SimPayloadBuffersBrawlerTest.cpp's) add dAttackRadialSimulation::wireSyncSize() to the core's
// kCoreBytes and spell no number; the radial's number is pinned here, in its own folder, so a deliberate
// radial wire change edits this file, beside the state-version bump when one is due. The two slice pins
// and their comments moved verbatim from WireFootprint's section 2: "here" and "section 1" in them mean
// that case.
TEST_CASE("RadialWireSize.TheRadialSlicesAndWireSyncSize", "[DAttack]")
{
    // [og-brawler-feature-separation A24c] The sum of the two slices below, as the composite counts it.
    // A CHECK, first, so a slice that grows fails this pin and the slice's own REQUIRE in one run.
    CHECK(dAttackRadialSimulation::wireSyncSize() == 83u);

    // [og-netcode-v2-field-defects task 9, 2026-09-23] THE RADIAL SLICE, first pinned here, one
    // byte smaller than it was: `hasHitGuard` left it (see section 1). 61 -> 60 B, measured on the
    // tree after the removal (a probe pin's failure expansion read `60 == 1`), not derived.
    //
    // [og-netcode-v2-field-defects task 27, 2026-09-26] 60 -> 63 B: `hitTargets`, 3 x 1 B, appended.
    // The InitialConditions half is pinned here for the first time, at 20 B (4 + 12 + 4) after
    // `activeRootBodyId` (4 B) left it.
    REQUIRE(syncSize<dAttackRadialSimulation::State>() == 63u);
    REQUIRE(syncSize<dAttackRadialSimulation::InitialConditions>() == 20u);
}

#endif // WITH_LOW_LEVEL_TESTS
