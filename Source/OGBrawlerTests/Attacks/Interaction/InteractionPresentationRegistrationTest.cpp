// SPDX-License-Identifier: BUSL-1.1
// docs/InteractionPresentationRegistrationTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "OGBrawler/Presentation/BrawlerPresentation.h"

#include "catch_amalgamated.hpp"

#include "GoldenTraceInteractionScenario.h"
#include "../Projectile/GoldenTraceProjectileScenario.h"
#include "../Radial/GoldenTraceRadialScenario.h"
#include "../../GoldenTrace/GoldenTraceScene.h"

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
    std::optional<simulatableBrawler::PlayerInput> getLastRelayedInput(unsigned int) const { return std::nullopt; }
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
} // namespace

} // namespace presentationRegistrationTest

TEST_CASE("PresentationRegistration.ThePoseCarriesTheRadialInitialConditionsActiveSequenceOnEveryTick",
    "[CharacterViz][PresentationRegistration]")
{
    using namespace presentationRegistrationTest;
    checkSweep(sweepPoseFrames<goldenTraceInteractionScenario::Scenario>(), "interaction", true, true);
    checkSweep(sweepPoseFrames<goldenTraceRadialScenario::Scenario>(), "radial", true, false);
    checkSweep(sweepPoseFrames<goldenTraceProjectileScenario::Scenario>(), "projectile", false, true);
}

#endif // WITH_LOW_LEVEL_TESTS
