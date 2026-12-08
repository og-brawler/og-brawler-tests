// SPDX-License-Identifier: BUSL-1.1
// docs/PresentationRegistrationTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "OGBrawler/Presentation/BrawlerPresentation.h"

#include "catch_amalgamated.hpp"

#include "GoldenTrace/GoldenTraceInteractionScenario.h"
#include "GoldenTrace/GoldenTraceProjectileScenario.h"
#include "GoldenTrace/GoldenTraceRadialScenario.h"
#include "GoldenTrace/GoldenTraceScene.h"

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

struct NoLocalInput
{
    bool hasInputComponent() const { return false; }
    glm::vec3 buildAimDirection() const { return simFrame::kForward; }
};

struct OneCharacterRuntime
{
    unsigned int key = 0u;
    const simulatableBrawler::AllState* state = nullptr;

    const simulatableBrawler::AllState* findDisplayVizState(unsigned int id) const
    {
        return id == key ? state : nullptr;
    }
};

struct PoseSweep
{
    unsigned int checkedTicks = 0u;
    unsigned int mismatches = 0u;
    std::string firstMismatch;
    unsigned int swingTicks = 0u;
    unsigned int hadoukenTicks = 0u;
    unsigned int ticksWhereTheQueuedIdDiffers = 0u;
};

template <goldenTraceScene::Scenario ScenarioT>
PoseSweep sweepPoseFrames()
{
    goldenTraceScene::Scene<ScenarioT> scene(std::nullopt, 1.f);
    PoseSweep sweep;
    for (std::uint32_t tick = 1u; tick <= ScenarioT::kScenarioTicks; ++tick)
    {
        scene.step(tick);
        for (const goldenTraceScene::Character& character : ScenarioT::characters())
        {
            const simulatableBrawler::AllState& all
                = scene.storage.template get<SimulatableBrawler>(character.id).getAllState();
            const OneCharacterRuntime runtime{character.id, &all};
            const std::optional<brawlerPresentation::BrawlerPoseFrame> frame = brawlerPresentation::poseFrameOf(
                runtime, static_cast<SimCharacterId>(character.id), glm::vec3(0.f), static_cast<const NoLocalInput*>(nullptr));
            if (!frame.has_value())
            {
                if (sweep.mismatches == 0u)
                    sweep.firstMismatch = "tick " + std::to_string(tick) + " character " + std::to_string(character.id)
                        + ": no pose frame";
                ++sweep.mismatches;
                continue;
            }
            ++sweep.checkedTicks;

            const unsigned int todays = all.getState().get<dAttackRadialSimulation::InitialConditions>().activeAttackSequence;
            if (frame->activeAttackSequence != todays)
            {
                if (sweep.mismatches == 0u)
                    sweep.firstMismatch = "tick " + std::to_string(tick) + " character " + std::to_string(character.id)
                        + ": pose " + std::to_string(frame->activeAttackSequence) + " radial IC " + std::to_string(todays);
                ++sweep.mismatches;
            }
            sweep.swingTicks += isRealAttackSequence(todays) ? 1u : 0u;
            sweep.hadoukenTicks += todays == kHadoukenSequenceSentinel ? 1u : 0u;
            sweep.ticksWhereTheQueuedIdDiffers
                += all.getState().get<dAttackMachineSimulation::State>().m_queuedAttackSequence != todays ? 1u : 0u;
        }
    }
    return sweep;
}

void checkSweep(const PoseSweep& sweep, const char* scenario, bool expectsSwings, bool expectsHadoukens)
{
    INFO(scenario);
    INFO(sweep.firstMismatch);
    CHECK(sweep.mismatches == 0u);
    CHECK(sweep.checkedTicks > 0u);
    CHECK(sweep.ticksWhereTheQueuedIdDiffers > 0u);
    if (expectsSwings)
        CHECK(sweep.swingTicks > 0u);
    if (expectsHadoukens)
        CHECK(sweep.hadoukenTicks > 0u);
}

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

TEST_CASE("PresentationRegistration.ThePoseCarriesTheRadialInitialConditionsActiveSequenceOnEveryTick",
    "[CharacterViz][PresentationRegistration]")
{
    using namespace presentationRegistrationTest;
    checkSweep(sweepPoseFrames<goldenTraceInteractionScenario::Scenario>(), "interaction", true, true);
    checkSweep(sweepPoseFrames<goldenTraceRadialScenario::Scenario>(), "radial", true, false);
    checkSweep(sweepPoseFrames<goldenTraceProjectileScenario::Scenario>(), "projectile", false, true);
}

#endif // WITH_LOW_LEVEL_TESTS
