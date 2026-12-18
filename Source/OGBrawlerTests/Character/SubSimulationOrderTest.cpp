// SPDX-License-Identifier: BUSL-1.1
// docs/SubSimulationOrderTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGBrawler/BrawlerComposition.h"
#include "OGSimulation/SimulatableList.h"
#include "OGSimulation/SimulationDependencies.h"
#include "OGSimulation/SubSimulationList.h"

#include <cstddef>
#include <tuple>
#include <type_traits>

namespace
{
namespace subSimulationOrder
{

using Machine    = dAttackMachineSimulation::SubSimulation;
using Guard      = dAttackGuardSimulation::SubSimulation;
using Projectile = brawlerProjectileSimulation::SubSimulation;
using Radial     = dAttackRadialSimulation::SubSimulation;
using Ringout    = brawlerRingout::SubSimulation;
using Movement   = brawlerMovementSimulation::SubSimulation;

struct NoIntegratesBefore
{
};

template <typename SubSimT>
struct IntegratesBeforeOf
{
    using type = NoIntegratesBefore;
};

template <typename SubSimT>
    requires requires { typename SubSimT::IntegratesBefore; }
struct IntegratesBeforeOf<SubSimT>
{
    using type = typename SubSimT::IntegratesBefore;
};

template <typename SubSimT>
using IntegratesBeforeOf_t = typename IntegratesBeforeOf<SubSimT>::type;

template <typename ListT>
struct DeclaredOrderHolds;

template <typename... SubSimTs>
struct DeclaredOrderHolds<SubSimulationList<SubSimTs...>>
    : std::bool_constant<subSimulationDetail::declaredOrderHolds<SubSimTs...>>
{
};

template <typename SubSimT, typename SliceT>
struct ExternalReads
    : std::bool_constant<compositeDetail::isInTuple<SliceT&, typename SubSimT::Dependencies::External::Types>
          || compositeDetail::isInTuple<const SliceT&, typename SubSimT::Dependencies::External::Types>>
{
};

template <typename... ListTs>
struct JoinedDeclarations
{
    using type = PhysicsDeclarationList<>;
};

template <typename... DeclarationTs>
struct JoinedDeclarations<PhysicsDeclarationList<DeclarationTs...>>
{
    using type = PhysicsDeclarationList<DeclarationTs...>;
};

template <typename... FirstTs, typename... SecondTs, typename... RestTs>
struct JoinedDeclarations<PhysicsDeclarationList<FirstTs...>, PhysicsDeclarationList<SecondTs...>, RestTs...>
    : JoinedDeclarations<PhysicsDeclarationList<FirstTs..., SecondTs...>, RestTs...>
{
};

template <typename ListT>
struct DistinctDeclarations;

template <typename... DeclarationTs>
struct DistinctDeclarations<PhysicsDeclarationList<DeclarationTs...>>
{
    static consteval std::size_t count()
    {
        constexpr std::size_t firstIndex[] = { subSimulationDetail::indexOf<DeclarationTs, DeclarationTs...>()..., 0u };
        std::size_t distinct = 0;
        for (std::size_t index = 0; index < sizeof...(DeclarationTs); ++index)
            if (firstIndex[index] == index)
                ++distinct;
        return distinct;
    }

    static constexpr std::size_t value = count();
};

template <typename ListT>
struct BodiesDeclaredBy;

template <typename... SubSimTs>
struct BodiesDeclaredBy<SubSimulationList<SubSimTs...>>
    : std::integral_constant<std::size_t,
          DistinctDeclarations<typename JoinedDeclarations<
              subSimulationDetail::PhysicsDeclarationsOf_t<SubSimTs>...>::type>::value>
{
};

} // namespace subSimulationOrder
} // namespace

TEST_CASE("Character.SubSimulationOrder.TheListIsTodaysRunOrder", "[SimulatableBrawler][SubSimulationOrder]")
{
    using namespace subSimulationOrder;

    CHECK(std::is_same_v<simulatableBrawler::SubSimulations,
                         SubSimulationList<brawlerGround::SubSimulation, Machine, Guard, Projectile, Radial, Ringout, Movement,
                             brawlerPulse::SubSimulation>>);
}

TEST_CASE("Character.SubSimulationOrder.ExecutionOrderIsTheListsDependencies", "[SimulatableBrawler][SubSimulationOrder]")
{
    using namespace subSimulationOrder;

    CHECK(std::is_same_v<simulatableBrawler::ExecutionOrder,
                         SubSimulationDependencies_t<simulatableBrawler::SubSimulations>>);
    CHECK(std::is_same_v<simulatableBrawler::ExecutionOrder,
                         std::tuple<brawlerGround::SubSimulation::Dependencies, Machine::Dependencies,
                                    Guard::Dependencies, Projectile::Dependencies, Radial::Dependencies,
                                    Ringout::Dependencies, Movement::Dependencies,
                                    brawlerPulse::SubSimulation::Dependencies>>);
    constexpr auto violation =
        findFirstListViolation<simulatableBrawler::SubSimulations, simulatableBrawler::DerivedState>();
    CHECK(violation.kind == compositeDetail::ViolationKind::None);
}

TEST_CASE("Character.SubSimulationOrder.TheThreeCapsuleReadersIntegrateBeforeMovement", "[SimulatableBrawler][SubSimulationOrder]")
{
    using namespace subSimulationOrder;

    CHECK(std::is_same_v<IntegratesBeforeOf_t<brawlerGround::SubSimulation>, SubSimulationList<Movement>>);
    CHECK(std::is_same_v<IntegratesBeforeOf_t<Machine>, SubSimulationList<Movement>>);
    CHECK(std::is_same_v<IntegratesBeforeOf_t<Guard>, SubSimulationList<Movement>>);
    CHECK(std::is_same_v<IntegratesBeforeOf_t<Radial>, SubSimulationList<Movement>>);
    CHECK(std::is_same_v<IntegratesBeforeOf_t<Projectile>, NoIntegratesBefore>);
    CHECK(std::is_same_v<IntegratesBeforeOf_t<Ringout>, NoIntegratesBefore>);
    CHECK(std::is_same_v<IntegratesBeforeOf_t<Movement>, NoIntegratesBefore>);

    CHECK(DeclaredOrderHolds<simulatableBrawler::SubSimulations>::value);
    CHECK_FALSE(DeclaredOrderHolds<SubSimulationList<Machine, Movement, Guard>>::value);
    CHECK_FALSE(DeclaredOrderHolds<SubSimulationList<Movement, Radial>>::value);
    CHECK_FALSE(DeclaredOrderHolds<SubSimulationList<Movement, Machine>>::value);
}

TEST_CASE("Character.SubSimulationOrder.TheCapsuleReadersDeclareNoMovementStateRead", "[SimulatableBrawler][SubSimulationOrder]")
{
    using namespace subSimulationOrder;

    CHECK_FALSE(ExternalReads<Machine, brawlerMovementSimulation::State>::value);
    CHECK_FALSE(ExternalReads<Guard, brawlerMovementSimulation::State>::value);
    CHECK_FALSE(ExternalReads<Radial, brawlerMovementSimulation::State>::value);
}

TEST_CASE("Character.SubSimulationOrder.TheRenderSnapshotCountsTheListsBodies", "[SimulatableBrawler][SubSimulationOrder]")
{
    using namespace subSimulationOrder;

    constexpr std::size_t bodiesPerSlot =
        apply_t<brawlerComposition::BodiesPerSlotOf, SimulatableList<SimulatableBrawler>>::value;
    CHECK(bodiesPerSlot == 7u);
    CHECK(bodiesPerSlot == BodiesDeclaredBy<simulatableBrawler::SubSimulations>::value);
}

#endif // WITH_LOW_LEVEL_TESTS
