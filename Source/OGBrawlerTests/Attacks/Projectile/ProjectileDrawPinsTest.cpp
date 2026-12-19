// SPDX-License-Identifier: BUSL-1.1
// docs/ProjectileDrawPinsTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "../../PresentationDrawListGroups.h"

#include <cstddef>
#include <cstdio>
#include <iterator>
#include <string>
#include <vector>

namespace
{
namespace projectileDrawPins
{

using presentationDrawListGroups::GroupPin;

constexpr GroupPin kA18ProjectilePins[] = {
    {"aim.idle/0/none", 0u, 0x4d25767f9dce13f5ull},
    {"aim.swing/0/none", 0u, 0x4d25767f9dce13f5ull},
    {"block/0/none", 2u, 0x55f8666f3628b26bull},
    {"aim.idle/0/left", 0u, 0x4d25767f9dce13f5ull},
    {"aim.swing/0/left", 0u, 0x4d25767f9dce13f5ull},
    {"block/0/left", 2u, 0x55f8666f3628b26bull},
    {"aim.idle/0/right", 0u, 0x4d25767f9dce13f5ull},
    {"aim.swing/0/right", 0u, 0x4d25767f9dce13f5ull},
    {"block/0/right", 2u, 0x55f8666f3628b26bull},
    {"legacyArcs.idle/0", 0u, 0x4d25767f9dce13f5ull},
    {"legacyArcs.attacking/0", 0u, 0x4d25767f9dce13f5ull},
    {"aim.idle/37/none", 0u, 0x4d25767f9dce13f5ull},
    {"aim.swing/37/none", 0u, 0x4d25767f9dce13f5ull},
    {"block/37/none", 2u, 0xb615d443ff5f9c3bull},
    {"aim.idle/37/left", 0u, 0x4d25767f9dce13f5ull},
    {"aim.swing/37/left", 0u, 0x4d25767f9dce13f5ull},
    {"block/37/left", 2u, 0xb615d443ff5f9c3bull},
    {"aim.idle/37/right", 0u, 0x4d25767f9dce13f5ull},
    {"aim.swing/37/right", 0u, 0x4d25767f9dce13f5ull},
    {"block/37/right", 2u, 0xb615d443ff5f9c3bull},
    {"legacyArcs.idle/37", 0u, 0x4d25767f9dce13f5ull},
    {"legacyArcs.attacking/37", 0u, 0x4d25767f9dce13f5ull},
    {"aim.idle/90/none", 0u, 0x4d25767f9dce13f5ull},
    {"aim.swing/90/none", 0u, 0x4d25767f9dce13f5ull},
    {"block/90/none", 2u, 0x92072b1d0741faf3ull},
    {"aim.idle/90/left", 0u, 0x4d25767f9dce13f5ull},
    {"aim.swing/90/left", 0u, 0x4d25767f9dce13f5ull},
    {"block/90/left", 2u, 0x92072b1d0741faf3ull},
    {"aim.idle/90/right", 0u, 0x4d25767f9dce13f5ull},
    {"aim.swing/90/right", 0u, 0x4d25767f9dce13f5ull},
    {"block/90/right", 2u, 0x92072b1d0741faf3ull},
    {"legacyArcs.idle/90", 0u, 0x4d25767f9dce13f5ull},
    {"legacyArcs.attacking/90", 0u, 0x4d25767f9dce13f5ull},
    {"aim.idle/200/none", 0u, 0x4d25767f9dce13f5ull},
    {"aim.swing/200/none", 0u, 0x4d25767f9dce13f5ull},
    {"block/200/none", 2u, 0x6ee845347d0f16d7ull},
    {"aim.idle/200/left", 0u, 0x4d25767f9dce13f5ull},
    {"aim.swing/200/left", 0u, 0x4d25767f9dce13f5ull},
    {"block/200/left", 2u, 0x6ee845347d0f16d7ull},
    {"aim.idle/200/right", 0u, 0x4d25767f9dce13f5ull},
    {"aim.swing/200/right", 0u, 0x4d25767f9dce13f5ull},
    {"block/200/right", 2u, 0x6ee845347d0f16d7ull},
    {"legacyArcs.idle/200", 0u, 0x4d25767f9dce13f5ull},
    {"legacyArcs.attacking/200", 0u, 0x4d25767f9dce13f5ull},
    {"aim.idle/300/none", 0u, 0x4d25767f9dce13f5ull},
    {"aim.swing/300/none", 0u, 0x4d25767f9dce13f5ull},
    {"block/300/none", 2u, 0xecfc6e0463bcdd8full},
    {"aim.idle/300/left", 0u, 0x4d25767f9dce13f5ull},
    {"aim.swing/300/left", 0u, 0x4d25767f9dce13f5ull},
    {"block/300/left", 2u, 0xecfc6e0463bcdd8full},
    {"aim.idle/300/right", 0u, 0x4d25767f9dce13f5ull},
    {"aim.swing/300/right", 0u, 0x4d25767f9dce13f5ull},
    {"block/300/right", 2u, 0xecfc6e0463bcdd8full},
    {"legacyArcs.idle/300", 0u, 0x4d25767f9dce13f5ull},
    {"legacyArcs.attacking/300", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.idle/0/none", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.swing/0/none", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/block/0/none", 2u, 0x55f8666f3628b26bull},
    {"slope30/aim.idle/0/left", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.swing/0/left", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/block/0/left", 2u, 0x55f8666f3628b26bull},
    {"slope30/aim.idle/0/right", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.swing/0/right", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/block/0/right", 2u, 0x55f8666f3628b26bull},
    {"slope30/legacyArcs.idle/0", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/legacyArcs.attacking/0", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.idle/37/none", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.swing/37/none", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/block/37/none", 2u, 0xb615d443ff5f9c3bull},
    {"slope30/aim.idle/37/left", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.swing/37/left", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/block/37/left", 2u, 0xb615d443ff5f9c3bull},
    {"slope30/aim.idle/37/right", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.swing/37/right", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/block/37/right", 2u, 0xb615d443ff5f9c3bull},
    {"slope30/legacyArcs.idle/37", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/legacyArcs.attacking/37", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.idle/90/none", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.swing/90/none", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/block/90/none", 2u, 0x92072b1d0741faf3ull},
    {"slope30/aim.idle/90/left", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.swing/90/left", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/block/90/left", 2u, 0x92072b1d0741faf3ull},
    {"slope30/aim.idle/90/right", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.swing/90/right", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/block/90/right", 2u, 0x92072b1d0741faf3ull},
    {"slope30/legacyArcs.idle/90", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/legacyArcs.attacking/90", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.idle/200/none", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.swing/200/none", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/block/200/none", 2u, 0x6ee845347d0f16d7ull},
    {"slope30/aim.idle/200/left", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.swing/200/left", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/block/200/left", 2u, 0x6ee845347d0f16d7ull},
    {"slope30/aim.idle/200/right", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.swing/200/right", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/block/200/right", 2u, 0x6ee845347d0f16d7ull},
    {"slope30/legacyArcs.idle/200", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/legacyArcs.attacking/200", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.idle/300/none", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.swing/300/none", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/block/300/none", 2u, 0xecfc6e0463bcdd8full},
    {"slope30/aim.idle/300/left", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.swing/300/left", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/block/300/left", 2u, 0xecfc6e0463bcdd8full},
    {"slope30/aim.idle/300/right", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/aim.swing/300/right", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/block/300/right", 2u, 0xecfc6e0463bcdd8full},
    {"slope30/legacyArcs.idle/300", 0u, 0x4d25767f9dce13f5ull},
    {"slope30/legacyArcs.attacking/300", 0u, 0x4d25767f9dce13f5ull},
    {"echo.local/frame0", 0u, 0x4d25767f9dce13f5ull},
    {"echo.local/frame1", 0u, 0x4d25767f9dce13f5ull},
    {"echo.local/frame2", 0u, 0x4d25767f9dce13f5ull},
    {"echo.local/frame3", 0u, 0x4d25767f9dce13f5ull},
    {"echo.remote/held", 0u, 0x4d25767f9dce13f5ull},
    {"echo.remote/none", 0u, 0x4d25767f9dce13f5ull},
    {"echo.noInputCollection", 0u, 0x4d25767f9dce13f5ull},
};

} // namespace projectileDrawPins
} // namespace

TEST_CASE("ProjectileDrawPins.TheProjectileGroupIsA18sProjectileCalls", "[CharacterViz][PresentationDrawList]")
{
    using namespace projectileDrawPins;
    using namespace presentationDrawListGroups;
    const std::vector<ScenarioGroups> scenarios = groupsOfEveryScenario();
    REQUIRE(scenarios.size() == std::size(kA18ProjectilePins));
    int matched = 0;
    for (const ScenarioGroups& groups : scenarios)
    {
        INFO(groups.name);
        const GroupPin* pin = pinOf(kA18ProjectilePins, groups.name);
        REQUIRE(pin != nullptr);
        CHECK(groups.projectile.calls == pin->calls);
        CHECK(groups.projectile.hash == pin->hash);
        matched += groups.projectile.calls == pin->calls && groups.projectile.hash == pin->hash ? 1 : 0;
    }
    std::printf("[ProjectileDrawPins.projectileGroup] scenarios=%zu matched=%d\n", scenarios.size(), matched);
    CHECK(matched == static_cast<int>(scenarios.size()));
}

#endif // WITH_LOW_LEVEL_TESTS
