// SPDX-License-Identifier: BUSL-1.1
// docs/RadialDrawPinsTest-rationale.md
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
namespace radialDrawPins
{

using presentationDrawListGroups::GroupPin;

constexpr GroupPin kA18RadialPins[] = {
    {"aim.idle/0/none", 11u, 0x6ecca92996ed3d05ull},
    {"aim.swing/0/none", 13u, 0x6391519693faeed9ull},
    {"block/0/none", 12u, 0x6b3efd5134ac57c3ull},
    {"aim.idle/0/left", 16u, 0xced45ba5c92846e2ull},
    {"aim.swing/0/left", 18u, 0x01170cdf48fb08e7ull},
    {"block/0/left", 16u, 0xced45ba5c92846e2ull},
    {"aim.idle/0/right", 16u, 0x2cfcc950eead024eull},
    {"aim.swing/0/right", 18u, 0x2dd0cbef1da984c7ull},
    {"block/0/right", 16u, 0x2cfcc950eead024eull},
    {"legacyArcs.idle/0", 26u, 0x5a02fc470a6de032ull},
    {"legacyArcs.attacking/0", 24u, 0x8fa2f6daff0fe162ull},
    {"aim.idle/37/none", 11u, 0xba60c6b7497c2b1eull},
    {"aim.swing/37/none", 13u, 0x590b3caff2d683c8ull},
    {"block/37/none", 12u, 0x422103aeeb08ac9cull},
    {"aim.idle/37/left", 16u, 0x0144c3b7409547e7ull},
    {"aim.swing/37/left", 18u, 0xc0c35db098b5cdedull},
    {"block/37/left", 16u, 0x0144c3b7409547e7ull},
    {"aim.idle/37/right", 16u, 0x3ebacbbbf8656584ull},
    {"aim.swing/37/right", 18u, 0xc6517bf758279885ull},
    {"block/37/right", 16u, 0x3ebacbbbf8656584ull},
    {"legacyArcs.idle/37", 26u, 0x3e3edadd627a668cull},
    {"legacyArcs.attacking/37", 24u, 0x7b9cd8062bee55b0ull},
    {"aim.idle/90/none", 11u, 0xea154ca0600dbf9bull},
    {"aim.swing/90/none", 12u, 0xbbb42259e6c7e35dull},
    {"block/90/none", 12u, 0x7d1cb95b716de57eull},
    {"aim.idle/90/left", 16u, 0x7b37845547bf5e6eull},
    {"aim.swing/90/left", 17u, 0x0a6584df8f8d10d6ull},
    {"block/90/left", 16u, 0x7b37845547bf5e6eull},
    {"aim.idle/90/right", 16u, 0x42e318f9e3eb38aeull},
    {"aim.swing/90/right", 17u, 0xf2a9c3bd178dcdd1ull},
    {"block/90/right", 16u, 0x42e318f9e3eb38aeull},
    {"legacyArcs.idle/90", 26u, 0x316efdd00134216cull},
    {"legacyArcs.attacking/90", 24u, 0x9747581f127d2b1aull},
    {"aim.idle/200/none", 11u, 0x2d30a2aaea2e5f2full},
    {"aim.swing/200/none", 12u, 0x26767a062f5e83e1ull},
    {"block/200/none", 12u, 0xf00c1f447a2e1d1aull},
    {"aim.idle/200/left", 16u, 0x88923472dfdccf79ull},
    {"aim.swing/200/left", 17u, 0x1753a4222b511a21ull},
    {"block/200/left", 16u, 0x88923472dfdccf79ull},
    {"aim.idle/200/right", 16u, 0xa5d2c9fdfcab0decull},
    {"aim.swing/200/right", 17u, 0x2497bd764e8262f7ull},
    {"block/200/right", 16u, 0xa5d2c9fdfcab0decull},
    {"legacyArcs.idle/200", 26u, 0xdafbdbc5c2660b1bull},
    {"legacyArcs.attacking/200", 24u, 0x72d8d74340ac46c2ull},
    {"aim.idle/300/none", 11u, 0xd0bee297d1f2e565ull},
    {"aim.swing/300/none", 13u, 0x6de8f8d935f8459bull},
    {"block/300/none", 12u, 0xe4f571db5bc0aa72ull},
    {"aim.idle/300/left", 16u, 0xa7bbf21924afbf3cull},
    {"aim.swing/300/left", 18u, 0x7ae999ac7aa6dfc6ull},
    {"block/300/left", 16u, 0xa7bbf21924afbf3cull},
    {"aim.idle/300/right", 16u, 0xa291560a029d2adaull},
    {"aim.swing/300/right", 18u, 0x1c4e8bcdeda31a92ull},
    {"block/300/right", 16u, 0xa291560a029d2adaull},
    {"legacyArcs.idle/300", 26u, 0x2a42df2ff4dcf209ull},
    {"legacyArcs.attacking/300", 24u, 0x3b5f4339ef0427e7ull},
    {"slope30/aim.idle/0/none", 29u, 0xa19fc18d0ba21d05ull},
    {"slope30/aim.swing/0/none", 31u, 0xde6c7725e80631acull},
    {"slope30/block/0/none", 30u, 0x7e278b7cb93fa811ull},
    {"slope30/aim.idle/0/left", 43u, 0x2f520d48374ac9cdull},
    {"slope30/aim.swing/0/left", 45u, 0xf9ce595c6ae99007ull},
    {"slope30/block/0/left", 43u, 0x2f520d48374ac9cdull},
    {"slope30/aim.idle/0/right", 43u, 0xcdf39509fc090ba0ull},
    {"slope30/aim.swing/0/right", 45u, 0x1af3bf0b18b25744ull},
    {"slope30/block/0/right", 43u, 0xcdf39509fc090ba0ull},
    {"slope30/legacyArcs.idle/0", 89u, 0x2293bee93fcc7068ull},
    {"slope30/legacyArcs.attacking/0", 87u, 0xe975abf44448a5e5ull},
    {"slope30/aim.idle/37/none", 29u, 0x5be0cfd6860befd9ull},
    {"slope30/aim.swing/37/none", 31u, 0x8af0f0ca510427ddull},
    {"slope30/block/37/none", 30u, 0xee055a2ecc5e209dull},
    {"slope30/aim.idle/37/left", 43u, 0xaa581b34adce19c7ull},
    {"slope30/aim.swing/37/left", 45u, 0x385fa37c1319f8c8ull},
    {"slope30/block/37/left", 43u, 0xaa581b34adce19c7ull},
    {"slope30/aim.idle/37/right", 43u, 0xb4b7983152d7c208ull},
    {"slope30/aim.swing/37/right", 45u, 0x7451db45ce21dc5aull},
    {"slope30/block/37/right", 43u, 0xb4b7983152d7c208ull},
    {"slope30/legacyArcs.idle/37", 89u, 0xdac7fab0e017466bull},
    {"slope30/legacyArcs.attacking/37", 87u, 0x505175953b612844ull},
    {"slope30/aim.idle/90/none", 29u, 0xc7b095c4bb9d8557ull},
    {"slope30/aim.swing/90/none", 30u, 0x0907b39bb7c33cd0ull},
    {"slope30/block/90/none", 30u, 0x55f85505dbd81080ull},
    {"slope30/aim.idle/90/left", 43u, 0x0501f5392f53a837ull},
    {"slope30/aim.swing/90/left", 44u, 0x8ceb7b0991ef60b9ull},
    {"slope30/block/90/left", 43u, 0x0501f5392f53a837ull},
    {"slope30/aim.idle/90/right", 43u, 0xf0a43460dc5b4961ull},
    {"slope30/aim.swing/90/right", 44u, 0xb80ada3ce80c72edull},
    {"slope30/block/90/right", 43u, 0xf0a43460dc5b4961ull},
    {"slope30/legacyArcs.idle/90", 89u, 0x3d76c01464b93765ull},
    {"slope30/legacyArcs.attacking/90", 87u, 0x56bab2dbb8de83d1ull},
    {"slope30/aim.idle/200/none", 29u, 0x299849851bc599d0ull},
    {"slope30/aim.swing/200/none", 30u, 0xfd3aad0a034189f5ull},
    {"slope30/block/200/none", 30u, 0x21a957031aba677cull},
    {"slope30/aim.idle/200/left", 43u, 0xe8c275e33ebe1110ull},
    {"slope30/aim.swing/200/left", 44u, 0x96847e6b20350bc9ull},
    {"slope30/block/200/left", 43u, 0xe8c275e33ebe1110ull},
    {"slope30/aim.idle/200/right", 43u, 0x0e8adb55e04441afull},
    {"slope30/aim.swing/200/right", 44u, 0xde753a0bfa28f724ull},
    {"slope30/block/200/right", 43u, 0x0e8adb55e04441afull},
    {"slope30/legacyArcs.idle/200", 89u, 0xc7544879da2bd67full},
    {"slope30/legacyArcs.attacking/200", 87u, 0x02b55cefbf88a523ull},
    {"slope30/aim.idle/300/none", 29u, 0x31fa526a9191e015ull},
    {"slope30/aim.swing/300/none", 31u, 0x5dcd921be09ad1a0ull},
    {"slope30/block/300/none", 30u, 0x4cd5e951f9a59d6dull},
    {"slope30/aim.idle/300/left", 43u, 0xbeb3bddff8825a3aull},
    {"slope30/aim.swing/300/left", 45u, 0x8e73a588c0db04dcull},
    {"slope30/block/300/left", 43u, 0xbeb3bddff8825a3aull},
    {"slope30/aim.idle/300/right", 43u, 0x883ba7732a24321bull},
    {"slope30/aim.swing/300/right", 45u, 0xf14aea63a5e0658full},
    {"slope30/block/300/right", 43u, 0x883ba7732a24321bull},
    {"slope30/legacyArcs.idle/300", 89u, 0xe089f0b0aab8a588ull},
    {"slope30/legacyArcs.attacking/300", 87u, 0xa5230702ddfe17dfull},
    {"echo.local/frame0", 16u, 0x78057d07647565aeull},
    {"echo.local/frame1", 16u, 0x259283909fdefa8dull},
    {"echo.local/frame2", 16u, 0xd9abf91e01c734beull},
    {"echo.local/frame3", 16u, 0xc5200be45aa42f48ull},
    {"echo.remote/held", 11u, 0x0fdac4e65b373d14ull},
    {"echo.remote/none", 0u, 0x4d25767f9dce13f5ull},
    {"echo.noInputCollection", 16u, 0xced45ba5c92846e2ull},
};

} // namespace radialDrawPins
} // namespace

TEST_CASE("RadialDrawPins.TheRadialGroupIsA18sRadialCalls", "[CharacterViz][PresentationDrawList]")
{
    using namespace radialDrawPins;
    using namespace presentationDrawListGroups;
    const std::vector<ScenarioGroups> scenarios = groupsOfEveryScenario();
    REQUIRE(scenarios.size() == std::size(kA18RadialPins));
    int matched = 0;
    for (const ScenarioGroups& groups : scenarios)
    {
        INFO(groups.name);
        const GroupPin* pin = pinOf(kA18RadialPins, groups.name);
        REQUIRE(pin != nullptr);
        CHECK(groups.radial.calls == pin->calls);
        CHECK(groups.radial.hash == pin->hash);
        matched += groups.radial.calls == pin->calls && groups.radial.hash == pin->hash ? 1 : 0;
    }
    std::printf("[RadialDrawPins.radialGroup] scenarios=%zu matched=%d\n", scenarios.size(), matched);
    CHECK(matched == static_cast<int>(scenarios.size()));
}

#endif // WITH_LOW_LEVEL_TESTS
