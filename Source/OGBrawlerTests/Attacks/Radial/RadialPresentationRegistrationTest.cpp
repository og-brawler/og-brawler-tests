// SPDX-License-Identifier: BUSL-1.1
// docs/RadialPresentationRegistrationTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "OGBrawler/Presentation/BrawlerPresentation.h"

#include "catch_amalgamated.hpp"


#include "OGBrawler/Attack/AttackId.h"
#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGBrawler/SimCharacterId.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGSimulation/QueryGeometry.h"
#include "OGSimulation/SimulationFrame.h"

#include "glm/mat4x4.hpp"
#include "glm/vec3.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace presentationRegistrationTest
{
namespace
{

struct CountingRegistrar
{
    int failuresLeft = 0;
    std::uint32_t nextId = 41u;
    int calls = 0;
    int successes = 0;
    std::vector<QueryVolumeDescriptor> received;

    std::optional<QueryVolumeId> operator()(const QueryVolumeDescriptor& descriptor)
    {
        ++calls;
        received.push_back(descriptor);
        if (failuresLeft > 0)
        {
            --failuresLeft;
            return std::nullopt;
        }
        ++successes;
        return QueryVolumeId{nextId++};
    }
};

bool isTodaysDescriptor(const QueryVolumeDescriptor& descriptor, const simulatableBrawler::StaticData& staticData)
{
    const SphereGeometry* sphere = std::get_if<SphereGeometry>(&descriptor.geometry);
    return sphere != nullptr
        && sphere->radius == staticData.m_attackCircle.getOuterRadius() * 2.f
        && descriptor.searchCategories.bits == collisionCategory::bodyAndGuard.bits
        && descriptor.offsetTransform == glm::mat4(1.f)
        && descriptor.traceCategory == collisionCategory::queryRouting;
}
} // namespace

} // namespace presentationRegistrationTest

TEST_CASE("PresentationRegistration.ARetryRegistersTheRadialVolumeExactlyOnce", "[CharacterViz][PresentationRegistration]")
{
    using namespace presentationRegistrationTest;
    static const simulatableBrawler::StaticData staticData;
    brawlerPresentation::BrawlerVizStates states;
    CountingRegistrar registrar;
    registrar.failuresLeft = 1;

    CHECK_FALSE(brawlerPresentation::registerVizVolumes(states, staticData, registrar));
    CHECK(registrar.calls == 1);
    CHECK(registrar.successes == 0);
    CHECK_FALSE(states.target.has_value());
    CHECK_FALSE(states.aim.has_value());
    CHECK_FALSE(states.blockPrediction.has_value());

    CHECK(brawlerPresentation::registerVizVolumes(states, staticData, registrar));
    CHECK(registrar.calls == 2);
    CHECK(registrar.successes == 1);
    REQUIRE(states.target.has_value());
    REQUIRE(states.blockPrediction.has_value());
    CHECK(states.aim.has_value());
    const std::vector<QueryVolumeId> expected{QueryVolumeId{41u}};
    CHECK(states.target->getVolumeIds() == expected);
    CHECK(states.blockPrediction->getVolumeIds() == expected);

    CHECK(brawlerPresentation::registerVizVolumes(states, staticData, registrar));
    CHECK(registrar.calls == 2);
    CHECK(registrar.successes == 1);
    CHECK(states.target->getVolumeIds() == expected);
    CHECK(states.blockPrediction->getVolumeIds() == expected);
}

TEST_CASE("PresentationRegistration.TheRegistrarReceivesTodaysDescriptor", "[CharacterViz][PresentationRegistration]")
{
    using namespace presentationRegistrationTest;
    static const simulatableBrawler::StaticData staticData;
    brawlerPresentation::BrawlerVizStates states;
    CountingRegistrar registrar;
    registrar.failuresLeft = 1;
    CHECK_FALSE(brawlerPresentation::registerVizVolumes(states, staticData, registrar));
    CHECK(brawlerPresentation::registerVizVolumes(states, staticData, registrar));
    REQUIRE(registrar.received.size() == 2u);
    CHECK(staticData.m_attackCircle.getOuterRadius() > 0.f);
    CHECK(isTodaysDescriptor(registrar.received[0], staticData));
    CHECK(isTodaysDescriptor(registrar.received[1], staticData));
}

#endif // WITH_LOW_LEVEL_TESTS
