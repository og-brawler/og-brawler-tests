// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"

#include <string>
#include <type_traits>
#include <vector>

TEST_CASE("DAttack.PhysicsBodyOrder.DeclarationNamesArePinnedInOrder", "[SimulatableBrawler][BodyOrderPin]")
{
    const simulatableBrawler::StaticData staticData;
    const SimulatableBrawler brawler(staticData);
    std::vector<std::string> names;
    brawler.getPhysicsComposite().forEach([&](const auto& decl)
    {
        using D = std::decay_t<decltype(decl)>;
        names.emplace_back(D::name);
    });

    const std::vector<std::string> pinned{ "WeaponAxis", "GuardAxis", "Projectile0", "Projectile1", "Projectile2", "CharacterCapsule", "PulseEmitter" };
    CHECK(names == pinned);
}

#endif
