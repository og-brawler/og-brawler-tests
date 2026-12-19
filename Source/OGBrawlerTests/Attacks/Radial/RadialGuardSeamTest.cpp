// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

#include "OGBrawler/Guard/GuardSeam.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attacks/Radial/RadialAttackIds.h"
#include "OGBrawler/Attack/AttackId.h"

#include "catch_amalgamated.hpp"

namespace guardSeamTests
{
    using brawlerGuard::SwingLane;
}

using namespace guardSeamTests;

TEST_CASE("GuardSeam.TheRadialLaneMapIsTodaysSequenceTest", "[DAttack]")
{
    CHECK(dAttackRadialSimulation::swingLaneOf(4u) == SwingLane::Centre);
    CHECK(dAttackRadialSimulation::swingLaneOf(0u) == SwingLane::FromLeft);
    CHECK(dAttackRadialSimulation::swingLaneOf(2u) == SwingLane::FromLeft);
    CHECK(dAttackRadialSimulation::swingLaneOf(1u) == SwingLane::FromRight);
    CHECK(dAttackRadialSimulation::swingLaneOf(3u) == SwingLane::FromRight);
    for (const unsigned int id : { 5u, 6u, 7u, 31u, 1000u, brawlerRadial::kOtherAttackStarted, InvalidAttackSequenceId })
        CHECK(dAttackRadialSimulation::swingLaneOf(id) == SwingLane::Unblockable);
}

#endif // WITH_LOW_LEVEL_TESTS
