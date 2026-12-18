// SPDX-License-Identifier: BUSL-1.1
// docs/HitEventOrderTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/Attack/HitEvent.h"
#include "OGBrawler/Attack/HitReaction.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
#include "OGBrawler/Attack/HitTargets.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGSimulation/BodyId.h"
#include "OGSimulation/SimulatableList.h"
#include "OGSimulation/SimulationObjectStorage.h"
#include "OGSimulation/SimulationDependencies.h"
#include "OGSimulation/SystemDependencies.h"

#include <cstddef>
#include <cstdint>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace hitEventOrderTests
{

using brawlerAttack::AttackerHitEvent;
using brawlerAttack::HitEvent;

struct TargetsDependencies
{
    using Owned           = OwnedDeps<>;
    using External        = ExternalDeps<>;
    using OwnedDerived    = OwnedDeps<>;
    using ExternalDerived = ExternalDeps<>;
    using Constants       = SimulatableConstants<simulatableBrawler::CharacterBindings>;
    Owned owned; External external; OwnedDerived ownedDerived; ExternalDerived externalDerived;
};
using TargetsDeclaration = SystemDependencies<SimulatableDependencies<SimulatableBrawler, TargetsDependencies>>;
using Handle = SystemHandle<SimulatableBrawler, TargetsDependencies>;

static_assert(!std::is_constructible_v<brawlerAttack::HitTargets<Handle>, std::vector<Handle>&&>);
static_assert(std::is_same_v<decltype(std::declval<const brawlerAttack::HitTargets<Handle>&>().findByRootBody(BodyId{})),
                             const Handle*>);

AttackerHitEvent event(unsigned int attackerId, SameTickPrecedence precedence, unsigned int attackId, std::uint32_t tag)
{
    AttackerHitEvent result;
    result.attackerId = attackerId;
    result.event.targetRootBodyId = BodyId{ tag };
    result.event.spec.sameTickPrecedence = precedence;
    result.event.attackId = attackId;
    return result;
}

std::vector<std::uint32_t> tagsInOrder(const std::vector<AttackerHitEvent>& events)
{
    std::vector<std::uint32_t> tags;
    for (const AttackerHitEvent& e : events)
        tags.push_back(e.event.targetRootBodyId.value);
    return tags;
}

struct Roster
{
    simulatableBrawler::StaticData staticData;
    SimulationObjectStorage<SimulatableBrawler> storage;

    void add(unsigned int id, std::uint32_t rootBody)
    {
        storage.add<SimulatableBrawler>(id, SimulatableBrawler(staticData));
        storage.get<SimulatableBrawler>(id).setCharacterBindings({ BodyId{ rootBody } });
    }

    std::vector<Handle> handles()
    {
        return makeSystemView<TargetsDeclaration>(storage).of<SimulatableBrawler>().sortedById();
    }
};

} // namespace hitEventOrderTests

TEST_CASE("HitEventOrder.PrecedenceIsTheFirstKey", "[DAttack]")
{
    using namespace hitEventOrderTests;
    std::vector<AttackerHitEvent> events = {
        event(1u, SameTickPrecedence::Overriding, 0u, 101u),
        event(7u, SameTickPrecedence::Normal, 9u, 102u),
        event(4u, SameTickPrecedence::Normal, 3u, 103u),
        event(0u, SameTickPrecedence::Overriding, 5u, 104u),
    };
    brawlerAttack::orderForApplication(events);
    CHECK(tagsInOrder(events) == std::vector<std::uint32_t>{ 103u, 102u, 104u, 101u });
}

TEST_CASE("HitEventOrder.AttackerIdIsTheSecondKey", "[DAttack]")
{
    using namespace hitEventOrderTests;
    std::vector<AttackerHitEvent> events = {
        event(5u, SameTickPrecedence::Normal, 0u, 201u),
        event(2u, SameTickPrecedence::Normal, 7u, 202u),
        event(3u, SameTickPrecedence::Normal, 4u, 203u),
    };
    brawlerAttack::orderForApplication(events);
    CHECK(tagsInOrder(events) == std::vector<std::uint32_t>{ 202u, 203u, 201u });
}

TEST_CASE("HitEventOrder.AttackIdIsTheThirdKey", "[DAttack]")
{
    using namespace hitEventOrderTests;
    std::vector<AttackerHitEvent> events = {
        event(3u, SameTickPrecedence::Normal, 6u, 301u),
        event(3u, SameTickPrecedence::Normal, 1u, 302u),
        event(3u, SameTickPrecedence::Normal, 4u, 303u),
        event(2u, SameTickPrecedence::Normal, 8u, 304u),
    };
    brawlerAttack::orderForApplication(events);
    CHECK(tagsInOrder(events) == std::vector<std::uint32_t>{ 304u, 302u, 303u, 301u });
}

TEST_CASE("HitEventOrder.EqualKeysKeepTheOrderTheyWereReportedIn", "[DAttack]")
{
    using namespace hitEventOrderTests;
    constexpr std::uint32_t kEvents = 240u;
    std::vector<AttackerHitEvent> events;
    for (std::uint32_t i = 0u; i < kEvents; ++i)
    {
        const SameTickPrecedence precedence = (i * 7u) % 5u < 2u ? SameTickPrecedence::Overriding : SameTickPrecedence::Normal;
        events.push_back(event((i * 5u) % 3u, precedence, (i * 3u) % 2u, i));
    }
    brawlerAttack::orderForApplication(events);
    REQUIRE(events.size() == kEvents);
    int keyInversions = 0;
    int reportInversions = 0;
    for (std::size_t i = 1; i < events.size(); ++i)
    {
        const AttackerHitEvent& a = events[i - 1];
        const AttackerHitEvent& b = events[i];
        const auto keyA = std::make_tuple(static_cast<int>(a.event.spec.sameTickPrecedence), a.attackerId, a.event.attackId);
        const auto keyB = std::make_tuple(static_cast<int>(b.event.spec.sameTickPrecedence), b.attackerId, b.event.attackId);
        if (keyB < keyA)
            ++keyInversions;
        if (keyA == keyB && b.event.targetRootBodyId.value < a.event.targetRootBodyId.value)
            ++reportInversions;
    }
    CHECK(keyInversions == 0);
    CHECK(reportInversions == 0);
}

TEST_CASE("HitEventOrder.ReportedHitsReservesAndGrowsPastTheReservation", "[DAttack]")
{
    using namespace hitEventOrderTests;
    brawlerHitRouting::derivedState::ReportedHits reported;
    CHECK(reported.events.empty());
    CHECK(reported.events.capacity() >= brawlerHitRouting::derivedState::kReportedHitsReservation);
    CHECK_FALSE(reported.attackerGuardBlocked);
    for (std::uint32_t i = 0u; i <= brawlerHitRouting::derivedState::kReportedHitsReservation; ++i)
        reported.events.push_back(event(0u, SameTickPrecedence::Normal, 0u, i).event);
    CHECK(reported.events.size() == brawlerHitRouting::derivedState::kReportedHitsReservation + 1u);
    CHECK(reported.events.back().targetRootBodyId.value == brawlerHitRouting::derivedState::kReportedHitsReservation);
}

TEST_CASE("HitTargets.FindsACharacterByItsRootBody", "[DAttack][SimulatableBrawler]")
{
    using namespace hitEventOrderTests;
    Roster roster;
    roster.add(2u, 22u);
    roster.add(0u, 20u);
    roster.add(1u, 21u);
    const brawlerAttack::HitTargets<Handle>::SortedBrawlers sorted = roster.handles();
    const brawlerAttack::HitTargets targets(sorted);
    CHECK(targets.findByRootBody(BodyId{ 20u }) == &sorted[0]);
    CHECK(targets.findByRootBody(BodyId{ 21u }) == &sorted[1]);
    CHECK(targets.findByRootBody(BodyId{ 22u }) == &sorted[2]);
}

TEST_CASE("HitTargets.IsNullForABodyNoCharacterOwns", "[DAttack][SimulatableBrawler]")
{
    using namespace hitEventOrderTests;
    Roster roster;
    roster.add(0u, 20u);
    roster.add(1u, 21u);
    const brawlerAttack::HitTargets<Handle>::SortedBrawlers sorted = roster.handles();
    const brawlerAttack::HitTargets targets(sorted);
    CHECK(targets.findByRootBody(BodyId{ 99u }) == nullptr);
    CHECK(targets.findByRootBody(BodyId{ 0u }) == nullptr);

    const brawlerAttack::HitTargets<Handle>::SortedBrawlers none;
    const brawlerAttack::HitTargets noTargets(none);
    CHECK(noTargets.findByRootBody(BodyId{ 20u }) == nullptr);
}

#endif
