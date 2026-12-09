// SPDX-License-Identifier: BUSL-1.1
// docs/HitDetectionSystemsTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/Attack/BrawlerHitRoutingSystem.h"
#include "OGBrawler/Attacks/Radial/RadialHitDetectionSystem.h"
#include "OGBrawler/Attacks/Projectile/ProjectileHitDetectionSystem.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "BrawlerTestInputs.h"
#include "OGBrawler/Attack/BrawlerInboundHit.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Guard/DAttackGuardSimulation.h"
#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGSimulation/SimulationObjectStorage.h"
#include "OGSimulation/SimulatableList.h"
#include "OGSimulation/SystemsExecutor.h"
#include "OGSimulation/SimulationTimeContext.h"
#include "OGSimulation/PhysicsBodyAdapter.h"
#include "OGSimulation/SpatialQueryAdapter.h"
#include "OGSimulation/PhysicsBodyState.h"
#include "OGSimulation/SpatialQueryResult.h"
#include "OGSimulation/SimulationFrame.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace hitDetectionSystemsTests
{

constexpr float kDt = 1.f / 60.f;

using Brawlers   = SimulatableList<SimulatableBrawler>;
using StaticData = simulatableBrawler::StaticData;

template <typename PhysicsT, typename QueryT>
struct DetectionAndRouting
{
    using Radial     = brawlerRadial::HitDetectionSystem<PhysicsT, QueryT>;
    using Projectile = brawlerProjectile::HitDetectionSystem<PhysicsT, QueryT>;
    using Exec = SimulationSystemsExecutor<Brawlers, StaticData, Radial, Projectile, brawlerHitRouting::System>;
    static Exec build(PhysicsT& phys, QueryT& query)
    {
        return Exec(systemsFromServices, phys, query);
    }
};

namespace melee
{
constexpr std::uint32_t kAttackerRoot     = 20u;
constexpr std::uint32_t kTargetRoot       = 21u;
constexpr std::uint32_t kTargetGuardBody  = 22u;
constexpr std::uint32_t kTargetGuardShape = 23u;
constexpr std::uint32_t kRadialVolume     = 7u;
constexpr float kTargetDistance = 1.5f;

struct Physics
{
    glm::mat4 guardTransform{ 1.f };

    glm::mat4 getBodyTransform(BodyId id) const
    { return id == BodyId{ kTargetGuardBody } ? guardTransform : glm::mat4(1.f); }
    void setBodyTransform(BodyId id, const glm::mat4& m)
    { if (id == BodyId{ kTargetGuardBody }) guardTransform = m; }
    void setBodyLinearVelocity(BodyId, const glm::vec3&)  {}
    void addBodyTorque(BodyId, const glm::vec3&)          {}
    void setBodyAngularVelocity(BodyId, const glm::vec3&) {}
    void addBodyAcceleration(BodyId, const glm::vec3&)    {}
    void addBodyVelocityChange(BodyId, const glm::vec3&)  {}
    glm::vec3 getBodyInertiaTensor(BodyId) const          { return glm::vec3(1.f); }
    PhysicsBodyState captureBodyState(BodyId) const       { return PhysicsBodyState{}; }
    bool isBodyResolvable(BodyId) const                   { return true; }
};
static_assert(PhysicsBodyAdapter<Physics>);

struct Query
{
    bool weaponOverlapsTarget = false;
    bool guardShapeEnabled    = false;
    mutable int radialOverlapCalls = 0;

    SpatialQueryReport overlap(const std::vector<QueryVolumeId>& volumeIds) const
    {
        const bool radial = std::find(volumeIds.begin(), volumeIds.end(),
                                      QueryVolumeId{ kRadialVolume }) != volumeIds.end();
        if (!radial)
            return SpatialQueryReport{};
        ++radialOverlapCalls;
        SpatialQueryReport report;
        if (!weaponOverlapsTarget)
            return report;

        SpatialQueryHit body{};
        body.objectPosition   = glm::vec3(0.f, 0.f, -kTargetDistance);
        body.bodyId           = BodyId{ kTargetRoot };
        body.rootBodyId       = BodyId{ kTargetRoot };
        body.objectCategories = CollisionCategories::single(collisionCategory::body);
        report.hits.push_back(body);

        if (guardShapeEnabled)
        {
            SpatialQueryHit guard{};
            guard.objectPosition   = glm::vec3(0.f, 0.f, -kTargetDistance);
            guard.bodyId           = BodyId{ kTargetGuardBody };
            guard.rootBodyId       = BodyId{ kTargetRoot };
            guard.objectCategories = CollisionCategories::single(collisionCategory::guard);
            report.hits.push_back(guard);
        }
        return report;
    }

    SweepHit sweep(QueryVolumeId, const glm::mat4&, const glm::vec3&) const { return SweepHit{}; }
    void setVolumeParentTransform(QueryVolumeId, const glm::mat4&) {}
    void enableShape(ShapeId id)  { if (id == ShapeId{ kTargetGuardShape }) guardShapeEnabled = true; }
    void disableShape(ShapeId id) { if (id == ShapeId{ kTargetGuardShape }) guardShapeEnabled = false; }
};
static_assert(SpatialQueryAdapter<Query>);

using Exec = DetectionAndRouting<Physics, Query>::Exec;

inline simulatableBrawler::PlayerInput makeInput(bool attackLeft, const glm::vec2& stick)
{
    return brawlerTestInputs::make({ .aimDirection       = glm::vec3(0.f, 0.f, -1.f),
                                     .attackLeft         = attackLeft,
                                     .moveStick          = stick,
                                     .moveDirectionWorld = simFrame::fromForwardRight(stick, 0.f),
                                     .flags              = 0u });
}

inline std::string attackerOutcome(const SimulatableBrawler& attacker)
{
    std::string text = "ledger:";
    const auto& ledger = attacker.getAllState().getState().get<dAttackRadialSimulation::State>().hitTargets;
    for (const SimCharacterId id : ledger)
        text += " " + std::to_string(static_cast<unsigned int>(id));
    return text + " hits " + std::to_string(attacker.getAllState().getDerivedState()
        .get<dAttackRadialSimulation::DerivedState>().getHitsThisTick().size()) + "; ";
}
} // namespace melee

namespace walkOrder
{
constexpr std::uint32_t kRootBase   = 40u;
constexpr std::uint32_t kVolumeBase = 30u;

struct Query
{
    mutable std::vector<unsigned int> radialAttackers;

    SpatialQueryReport overlap(const std::vector<QueryVolumeId>& volumeIds) const
    {
        for (const QueryVolumeId& v : volumeIds)
            if (v.value >= kVolumeBase && v.value < kVolumeBase + 3u)
                radialAttackers.push_back(v.value - kVolumeBase);
        return SpatialQueryReport{};
    }
    SweepHit sweep(QueryVolumeId, const glm::mat4&, const glm::vec3&) const { return SweepHit{}; }
    void setVolumeParentTransform(QueryVolumeId, const glm::mat4&) {}
    void enableShape(ShapeId)  {}
    void disableShape(ShapeId) {}
};
static_assert(SpatialQueryAdapter<Query>);

using Physics = melee::Physics;
using Exec    = DetectionAndRouting<Physics, Query>::Exec;
} // namespace walkOrder

TEST_CASE("HitDetectionSystems.TheRadialSystemWalksTheAttackersInAscendingId", "[DAttack][HitDetection]")
{
    using namespace walkOrder;
    StaticData staticData;
    staticData.m_movementStaticData.drivesBody = false;
    SimulationObjectStorage<SimulatableBrawler> storage;
    Physics phys;
    Query   query;
    Exec    exec = DetectionAndRouting<Physics, Query>::build(phys, query);

    const std::vector<unsigned int> registration = { 2u, 1u, 0u };
    for (const unsigned int id : registration)
    {
        storage.add<SimulatableBrawler>(id, SimulatableBrawler(staticData));
        auto& brawler = storage.get<SimulatableBrawler>(id);
        brawler.setCharacterBindings({ BodyId{ kRootBase + id } });
        brawler.editPhysicsComposite()
            .edit<dAttackRadialSimulation::PhysicsDeclaration>()
            .bindings.queryVolumeIds = { QueryVolumeId{ kVolumeBase + id } };
        exec.notifyCharacterRegistered(id, storage, staticData, /*isAuthority*/ true);
    }

    std::vector<unsigned int> storageOrder;
    storage.forEachSimulatable<SimulatableBrawler>(
        [&storageOrder](unsigned int id, SimulatableBrawler&) { storageOrder.push_back(id); });
    INFO("storage order: " << (storageOrder.size() == 3u
        ? std::to_string(storageOrder[0]) + "," + std::to_string(storageOrder[1]) + "," + std::to_string(storageOrder[2])
        : std::string("?")));
    REQUIRE(storageOrder.size() == 3u);
    REQUIRE_FALSE(std::is_sorted(storageOrder.begin(), storageOrder.end()));

    const glm::vec3 aim(0.f, 0.f, -1.f);
    int fullPasses = 0;
    for (std::uint32_t t = 0u; t < 6u; ++t)
    {
        query.radialAttackers.clear();
        exec.firePreIntegrate(SimulationTimeStep(t, false, false, false, kDt), storage, staticData, true);
        const std::vector<unsigned int> pass = query.radialAttackers;
        INFO("pre-integrate " << t << ": " << pass.size() << " radial overlaps, first "
             << (pass.empty() ? -1 : static_cast<int>(pass.front())));
        CHECK(std::is_sorted(pass.begin(), pass.end()));
        if (pass.size() == 3u)
            ++fullPasses;

        const bool press = t == 0u;
        const auto input = brawlerTestInputs::make({ .aimDirection       = aim,
                                                     .attackLeft         = press,
                                                     .moveStick          = press ? glm::vec2(0.f, -1.f) : glm::vec2(0.f),
                                                     .moveDirectionWorld = simFrame::fromForwardRight(
                                                         press ? glm::vec2(0.f, -1.f) : glm::vec2(0.f), 0.f),
                                                     .flags              = 0u });
        const SimulationTimeStep step(t, false, false, false, kDt);
        for (const unsigned int id : registration)
            storage.get<SimulatableBrawler>(id).integrate(step, input, phys, query, staticData);
        exec.firePostIntegrate(step, storage, staticData, true);
    }
    CHECK(fullPasses > 0);
}

TEST_CASE("HitDetectionSystems.TheNewSystemsHoldTheAdaptersTheExecutorWasGiven", "[DAttack][BrawlerProjectile]")
{
    using Systems = DetectionAndRouting<melee::Physics, melee::Query>;
    melee::Physics phys;
    melee::Query   query;
    Systems::Exec  exec = Systems::build(phys, query);
    CHECK(&exec.get<Systems::Radial>().physicsAdapter()     == &phys);
    CHECK(&exec.get<Systems::Radial>().queryAdapter()       == &query);
    CHECK(&exec.get<Systems::Projectile>().physicsAdapter() == &phys);
    CHECK(&exec.get<Systems::Projectile>().queryAdapter()   == &query);
}

TEST_CASE("HitDetectionSystems.TheRadialSystemForgetsATargetUnregisteredMidSwing", "[DAttack]")
{
    using namespace melee;
    StaticData staticData;
    staticData.m_movementStaticData.drivesBody = false;
    SimulationObjectStorage<SimulatableBrawler> storage;
    Physics phys;
    Query   query;
    Exec    exec = DetectionAndRouting<Physics, Query>::build(phys, query);
    const auto brawler = [&storage](unsigned int id) -> SimulatableBrawler&
    {
        return storage.get<SimulatableBrawler>(id);
    };

    storage.add<SimulatableBrawler>(0u, SimulatableBrawler(staticData));
    storage.add<SimulatableBrawler>(1u, SimulatableBrawler(staticData));
    brawler(0u).setCharacterBindings({ BodyId{ kAttackerRoot } });
    brawler(1u).setCharacterBindings({ BodyId{ kTargetRoot } });
    brawler(0u).editPhysicsComposite()
        .edit<dAttackRadialSimulation::PhysicsDeclaration>()
        .bindings.queryVolumeIds = { QueryVolumeId{ kRadialVolume } };
    auto& guard = brawler(1u).editPhysicsComposite().edit<dAttackGuardSimulation::PhysicsDeclaration>().bindings;
    guard.ownBodyId    = BodyId{ kTargetGuardBody };
    guard.parentBodyId = BodyId{ kTargetRoot };
    guard.shapeIds     = { ShapeId{ kTargetGuardShape } };
    exec.notifyCharacterRegistered(0u, storage, staticData, /*isAuthority*/ true);
    exec.notifyCharacterRegistered(1u, storage, staticData, /*isAuthority*/ true);
    exec.firePreIntegrate(SimulationTimeStep(0u, false, false, false, kDt), storage, staticData, true);

    const auto press   = makeInput(true, glm::vec2(0.f, -1.f));
    const auto release = makeInput(false, glm::vec2(0.f));
    const auto idle    = makeInput(false, glm::vec2(0.f));
    const auto integrate = [&](std::uint32_t t, unsigned int id, const simulatableBrawler::PlayerInput& input)
    {
        brawler(id).integrate(SimulationTimeStep(t, false, false, false, kDt), input, phys, query, staticData);
    };
    const auto fireAfterIntegrate = [&](std::uint32_t t)
    {
        exec.firePostIntegrate(SimulationTimeStep(t, false, false, false, kDt), storage, staticData, true);
        const int before = query.radialOverlapCalls;
        exec.firePreIntegrate(SimulationTimeStep(t + 1u, false, false, false, kDt), storage, staticData, true);
        return query.radialOverlapCalls - before;
    };
    const auto attackerHits = [&]() -> const std::vector<dAttackRadialSimulation::DAttackHit>&
    {
        return brawler(0u).getAllState().getDerivedState()
            .get<dAttackRadialSimulation::DerivedState>().getHitsThisTick();
    };

    integrate(0u, 0u, press);
    integrate(0u, 1u, idle);
    fireAfterIntegrate(0u);
    CHECK(attackerOutcome(brawler(0u)) == "ledger: 0 0 0 hits 0; ");

    exec.notifyCharacterUnregistered(1u, storage, staticData, /*isAuthority*/ true);
    storage.remove<SimulatableBrawler>(1u);
    query.weaponOverlapsTarget = true;

    integrate(1u, 0u, release);
    REQUIRE(fireAfterIntegrate(1u) == 1);
    CHECK(attackerHits().empty());
    CHECK(attackerOutcome(brawler(0u)) == "ledger: 0 0 0 hits 0; ");

    storage.add<SimulatableBrawler>(2u, SimulatableBrawler(staticData));
    brawler(2u).setCharacterBindings({ BodyId{ kTargetRoot } });
    exec.notifyCharacterRegistered(2u, storage, staticData, /*isAuthority*/ true);

    integrate(2u, 0u, release);
    integrate(2u, 2u, idle);
    REQUIRE(fireAfterIntegrate(2u) == 1);
    const auto& hits = attackerHits();
    REQUIRE(hits.size() == 1u);
    CHECK(static_cast<unsigned int>(hits[0].targetId) == 2u);
    CHECK(hits[0].hitRootBodyId == BodyId{ kTargetRoot });
    CHECK(brawler(2u).getAllState().getDerivedState().get<brawlerInboundHit::DerivedState>().wasHitThisTick);
    CHECK(attackerOutcome(brawler(0u)) == "ledger: 0 0 0 hits 1; ");
}

} // namespace hitDetectionSystemsTests

#endif // WITH_LOW_LEVEL_TESTS
