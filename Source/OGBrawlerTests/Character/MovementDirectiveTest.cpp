// SPDX-License-Identifier: BUSL-1.1
// docs/MovementDirectiveTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/Character/MovementDirective.h"
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
#include "OGBrawler/Guard/GuardSeam.h"
#include "OGBrawler/BrawlerSyncedPlayerInput.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/Attack/HitReaction.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGSimulation/SimulationDependencies.h"
#include "OGSimulation/SubSimulationList.h"

#include <array>
#include <cstdint>
#include <limits>
#include <tuple>
#include <type_traits>

namespace
{
namespace movementDirectiveTest
{

inline constexpr std::array<DAttackState, 4> kStates{
    DAttackState::Attacking, DAttackState::Idle, DAttackState::GuardFlinch, DAttackState::HitFlinch };
static_assert(kStates.size() == kDAttackStateCount);

inline constexpr std::array<HitReactionKind, 2> kReactions{ HitReactionKind::Stun, HitReactionKind::Knockback };

inline constexpr std::array<std::uint32_t, 4> kEndTicks{
    0u, 1u, 4242u, std::numeric_limits<std::uint32_t>::max() };

struct Old
{
    bool frozen;
    bool committed;
    bool locked;
};

Old oldValues(const dAttackMachineSimulation::State& machineState, std::uint8_t flags)
{
    Old old{};
    old.frozen = (flags & brawlerMovementSimulation::kInputFlagHoldGuard) != 0u
        || ((machineState.m_currentState == DAttackState::HitFlinch
                && machineState.m_hitReaction == HitReactionKind::Stun)
            || machineState.m_currentState == DAttackState::GuardFlinch);
    old.committed = machineState.m_currentState == DAttackState::HitFlinch
        && machineState.m_hitReaction == HitReactionKind::Knockback;
    old.locked = machineState.m_currentState == DAttackState::Attacking;
    return old;
}

struct MachineStateOwner
{
    using Owned     = OwnedDeps<dAttackMachineSimulation::State>;
    using External  = ExternalDeps<>;
    using InputType = dAttackMachineSimulation::PlayerInputView;
    Owned    owned;
    External external;
};

inline constexpr auto kShippedOrderViolation =
    findFirstListViolation<simulatableBrawler::SubSimulations, simulatableBrawler::DerivedState>();
inline constexpr auto kMachineFirstViolation =
    findFirstListViolation<std::tuple<MachineStateOwner, brawlerMovementSimulation::Dependencies>,
        simulatableBrawler::DerivedState>();
inline constexpr auto kMovementFirstViolation =
    findFirstListViolation<std::tuple<brawlerMovementSimulation::Dependencies, MachineStateOwner>,
        simulatableBrawler::DerivedState>();

} // namespace movementDirectiveTest
} // namespace

TEST_CASE("MovementDirective.EveryRowIsTheOldPredicates", "[BrawlerMovement][MovementDirective]")
{
    using namespace movementDirectiveTest;

    int rows = 0;
    int frozenRows = 0;
    int launchedRows = 0;
    int lockedRows = 0;
    for (const DAttackState machine : kStates)
    {
        for (const HitReactionKind reaction : kReactions)
        {
            for (const bool rooted : { false, true })
            {
                for (const std::uint32_t endTick : kEndTicks)
                {
                    dAttackMachineSimulation::State machineState;
                    machineState.m_currentState  = machine;
                    machineState.m_hitReaction   = reaction;
                    machineState.m_attackEndTick = endTick;
                    const std::uint8_t flags = rooted ? brawlerMovementSimulation::kInputFlagHoldGuard : std::uint8_t{ 0u };

                    const Old old = oldValues(machineState, flags);
                    const brawlerCharacter::MovementDirective directive = brawlerCharacter::directiveOf(machineState, rooted);

                    INFO("state=" << static_cast<int>(machine) << " reaction=" << static_cast<int>(reaction)
                         << " rooted=" << rooted << " endTick=" << endTick);
                    CHECK(directive.frozen == old.frozen);
                    CHECK(directive.launched == old.committed);
                    CHECK(directive.locked == old.locked);
                    CHECK(directive.attackEndTick == machineState.m_attackEndTick);

                    ++rows;
                    frozenRows += directive.frozen ? 1 : 0;
                    launchedRows += directive.launched ? 1 : 0;
                    lockedRows += directive.locked ? 1 : 0;
                }
            }
        }
    }

    REQUIRE(rows == 4 * 2 * 2 * 4);
    CHECK(frozenRows == 32 + 8 + 4);
    CHECK(launchedRows == 8);
    CHECK(lockedRows == 16);
}

TEST_CASE("MovementDirective.RootedIsTheOldBitTestOnEveryFlagsByte", "[BrawlerMovement][MovementDirective]")
{
    int rows = 0;
    int rootedRows = 0;
    for (unsigned int byte = 0u; byte <= 0xFFu; ++byte)
    {
        simulatableBrawler::SyncedPlayerInput input;
        input.flags = static_cast<std::uint8_t>(byte);
        const brawlerMovementSimulation::PlayerInputView view = brawlerMovementSimulation::PlayerInputView::from(input);

        const bool old = (view.flags & brawlerMovementSimulation::kInputFlagHoldGuard) != 0u;
        const bool rooted = brawlerGuard::rootsCharacter(input);

        INFO("flags=" << byte);
        CHECK(rooted == old);
        ++rows;
        rootedRows += rooted ? 1 : 0;
    }
    REQUIRE(rows == 256);
    CHECK(rootedRows == 128);
}

TEST_CASE("MovementDirective.MovementStillDeclaresTheMachineEdge", "[BrawlerMovement][MovementDirective]")
{
    using namespace movementDirectiveTest;

    STATIC_REQUIRE(std::is_same_v<brawlerMovementSimulation::Dependencies::External,
                                  ExternalDeps<const dAttackMachineSimulation::State&>>);

    STATIC_REQUIRE(kShippedOrderViolation.kind == compositeDetail::ViolationKind::None);
    STATIC_REQUIRE(kMachineFirstViolation.kind == compositeDetail::ViolationKind::None);
    STATIC_REQUIRE(kMovementFirstViolation.kind == compositeDetail::ViolationKind::ExecutionOrderViolation);
    STATIC_REQUIRE(kMovementFirstViolation.simA == 0u);
    STATIC_REQUIRE(kMovementFirstViolation.simB == 1u);
}

#endif // WITH_LOW_LEVEL_TESTS
