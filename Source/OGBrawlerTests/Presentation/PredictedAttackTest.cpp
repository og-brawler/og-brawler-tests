// SPDX-License-Identifier: BUSL-1.1
// docs/PredictedAttackTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/Presentation/PredictedAttack.h"

#include "../BrawlerSimulationMocks.h"

#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGSimulation/BodyId.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SimulationInputResolution.h"
#include "OGSimulation/SimulationTimeContext.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <type_traits>

namespace predictedAttackTests
{
namespace
{

using brawlerPresentation::kNoSwingSequence;
using brawlerPresentation::kThrowSequence;
using brawlerPresentation::NewestInputActions;
using brawlerPresentation::PredictedAttack;
using simulatableBrawler::PlayerInput;

struct StandingCharacter
{
    simulatableBrawler::StaticData staticData;
    SimulatableBrawler character;
    brawlerTestMocks::MockPhysicsAdapter phys{ 8u };
    brawlerTestMocks::MockSpatialQueryAdapter query;

    StandingCharacter()
        : character(staticData)
    {
        const BodyId capsule{ 5u };
        std::uint32_t nextBody = 0u;
        character.editPhysicsComposite().forEach([&](auto& decl)
        {
            using D = std::decay_t<decltype(decl)>;
            decl.bindings.ownBodyId = BodyId{ nextBody++ };
            decl.bindings.parentBodyId = capsule;
            decl.bindings.attachmentOffset = D::attachmentOffset(D::staticDataOf(staticData));
        });
        character.setCharacterBindings({ capsule });
    }

    std::uint32_t sequenceStartedBy(const PlayerInput& input)
    {
        character.integrate(SimulationTimeStep(1u, false, StepKind::Normal, 1.f / 60.f), input, phys, query, staticData);
        const auto& machine = character.getAllState().getState().get<dAttackMachineSimulation::State>();
        return machine.m_currentState == DAttackState::Attacking ? machine.m_activeAttackSequence : kNoSwingSequence;
    }
};

glm::vec3 atYaw(float yaw)
{
    return glm::angleAxis(yaw, simFrame::kTurnAxis) * simFrame::kForward;
}

PlayerInput press(bool attackLeft, bool attackRight, std::optional<float> moveYaw = std::nullopt)
{
    PlayerInput input = simulatableBrawler::getZeroPlayerInput();
    input.aimDirection = simFrame::kForward;
    input.attackLeft = attackLeft;
    input.attackRight = attackRight;
    if (moveYaw.has_value())
    {
        input.moveStick = glm::vec2(1.f, 0.f);
        input.moveDirectionWorld = atYaw(*moveYaw);
    }
    return input;
}

struct Captures
{
    std::map<std::uint32_t, PlayerInput> byTick;
    const PlayerInput* at(std::uint32_t tick) const
    {
        const auto it = byTick.find(tick);
        return it == byTick.end() ? nullptr : &it->second;
    }
};

struct Clock
{
    std::uint32_t predictionTick = 100u;
};

struct Tier
{
    std::int32_t clientEffectiveInputDelayTicks = 4;
};

struct Snapshot
{
    Clock clock;
    Tier tier;
};

struct Entry
{
    RelayedReadObservationRing relayedReadObservations;
    Captures localCaptures;
};

struct LiveInput
{
    bool live = true;
    bool hasInputComponent() const { return live; }
    PlayerInput buildLatestVisualizationInput() const { return press(false, false, glm::half_pi<float>()); }
};

} // namespace
} // namespace predictedAttackTests

TEST_CASE("PredictedAttack.IsTheAttackTheMachineStartsFromIdle", "[CharacterViz][PredictedAttack]")
{
    using namespace predictedAttackTests;
    std::set<std::uint32_t> seen;
    unsigned int mismatches = 0u;
    for (int aim = 0; aim < 4; ++aim)
        for (int move = -1; move < 24; ++move)
            for (int buttons = 0; buttons < 4; ++buttons)
                for (const std::uint32_t action : {inputSequence::kNoMatch, inputSequence::kHadoukenActionId})
                {
                    PlayerInput input = press((buttons & 1) != 0, (buttons & 2) != 0,
                        move < 0 ? std::nullopt : std::optional<float>(glm::two_pi<float>() * (static_cast<float>(move) + 0.3f) / 24.f));
                    input.aimDirection = atYaw(1.7f * static_cast<float>(aim));
                    input.triggeredActionId = action;
                    StandingCharacter character;
                    const std::uint32_t started = character.sequenceStartedBy(input);
                    INFO("aim " << aim << " move " << move << " buttons " << buttons << " action " << action);
                    CHECK(brawlerPresentation::attackStartedFromIdleBy(input) == started);
                    mismatches += brawlerPresentation::attackStartedFromIdleBy(input) == started ? 0u : 1u;
                    seen.insert(started);
                }
    CHECK(mismatches == 0u);
    CHECK(seen == std::set<std::uint32_t>{0u, 1u, 4u, kThrowSequence, kNoSwingSequence});
}

TEST_CASE("PredictedAttack.ALocalPressIsPendingFromTheLiveSampleUntilItsTickIsSimulated", "[CharacterViz][PredictedAttack]")
{
    using namespace predictedAttackTests;
    const PlayerInput released = press(false, false);
    const PlayerInput forward = press(false, true);
    const PlayerInput leftSwing = press(true, false, -glm::half_pi<float>());
    constexpr std::int32_t kDelay = 4;

    const Captures none;
    CHECK_FALSE(brawlerPresentation::localPredictedAttackOf(none, released, 100u, kDelay).has_value());
    CHECK(brawlerPresentation::localPredictedAttackOf(none, forward, 100u, kDelay) == PredictedAttack{4u, 105u});
    CHECK(brawlerPresentation::localPredictedAttackOf(none, forward, 100u, 0) == PredictedAttack{4u, 101u});
    CHECK(brawlerPresentation::localPredictedAttackOf(none, forward, 2u, 40) == PredictedAttack{4u, 43u});

    Captures tapped;
    for (std::uint32_t tick = 90u; tick <= 110u; ++tick)
        tapped.byTick[tick] = tick == 101u ? forward : released;
    for (std::uint32_t displayTick = 101u; displayTick <= 104u; ++displayTick)
        CHECK(brawlerPresentation::localPredictedAttackOf(tapped, released, displayTick, kDelay) == PredictedAttack{4u, 105u});
    CHECK_FALSE(brawlerPresentation::localPredictedAttackOf(tapped, released, 105u, kDelay).has_value());

    tapped.byTick[102u] = leftSwing;
    CHECK(brawlerPresentation::localPredictedAttackOf(tapped, released, 104u, kDelay) == PredictedAttack{4u, 105u});
    CHECK(brawlerPresentation::localPredictedAttackOf(tapped, released, 105u, kDelay) == PredictedAttack{1u, 106u});
}

TEST_CASE("PredictedAttack.ARelayedPressIsPendingUntilItsTickAndNeverLongerThanItsDelayAllows", "[CharacterViz][PredictedAttack]")
{
    using namespace predictedAttackTests;
    const PlayerInput pressed = press(false, true, glm::half_pi<float>());
    constexpr std::uint32_t kDelay = 6u;
    const auto at = [&](std::optional<std::uint32_t> appliesAt, std::uint32_t displayTick, std::optional<std::uint32_t> delay = 6u)
    { return brawlerPresentation::relayedPredictedAttackOf(pressed, appliesAt, delay, displayTick); };

    CHECK(at(106u, 100u) == PredictedAttack{0u, 106u});
    CHECK(at(106u, 105u) == PredictedAttack{0u, 106u});
    CHECK_FALSE(at(106u, 106u).has_value());
    CHECK_FALSE(at(106u, 107u).has_value());
    CHECK_FALSE(at(std::nullopt, 100u).has_value());
    CHECK_FALSE(at(106u, 100u, std::nullopt).has_value());
    CHECK(at(100u + kDelay + brawlerPresentation::kMaxRelayLeadTicks, 100u).has_value());
    CHECK_FALSE(at(100u + kDelay + brawlerPresentation::kMaxRelayLeadTicks + 1u, 100u).has_value());
    CHECK_FALSE(brawlerPresentation::relayedPredictedAttackOf(press(false, false), 106u, kDelay, 100u).has_value());
}

TEST_CASE("PredictedAttack.ReadsTheSourceOfTheCharactersNewestInput", "[CharacterViz][PredictedAttack]")
{
    using namespace predictedAttackTests;
    const Snapshot snapshot;
    Entry entry;
    RelayedReadObservation read;
    read.simTick = 100u;
    read.probeTick = 94u;
    read.probeTickFormed = true;
    entry.relayedReadObservations.note(read);
    LiveInput live;
    const std::optional<PlayerInput> relayed = press(true, false, -glm::half_pi<float>());
    const NewestInputActions relayedActions{true, false, inputSequence::kNoMatch, 104u};
    const NewestInputActions liveActions{false, true, inputSequence::kNoMatch, 105u};

    CHECK(brawlerPresentation::predictedAttackOf(snapshot, entry, relayed, &live, liveActions) == PredictedAttack{0u, 105u});
    CHECK(brawlerPresentation::predictedAttackOf(snapshot, entry, relayed, &live,
              NewestInputActions{false, false, inputSequence::kHadoukenActionId, 105u})
        == PredictedAttack{kThrowSequence, 105u});
    entry.localCaptures.byTick[98u] = press(false, true);
    CHECK(brawlerPresentation::predictedAttackOf(snapshot, entry, relayed, &live, liveActions) == PredictedAttack{4u, 102u});

    live.live = false;
    CHECK(brawlerPresentation::predictedAttackOf(snapshot, entry, relayed, &live, relayedActions) == PredictedAttack{1u, 104u});
    CHECK(brawlerPresentation::predictedAttackOf(snapshot, entry, relayed, static_cast<const LiveInput*>(nullptr), relayedActions)
        == PredictedAttack{1u, 104u});
    CHECK_FALSE(brawlerPresentation::predictedAttackOf(snapshot, entry, relayed, &live, std::nullopt).has_value());
    CHECK_FALSE(brawlerPresentation::predictedAttackOf(snapshot, entry, std::nullopt, &live, relayedActions).has_value());
}

#endif // WITH_LOW_LEVEL_TESTS
