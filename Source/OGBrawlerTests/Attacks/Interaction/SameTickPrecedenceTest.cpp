// SPDX-License-Identifier: BUSL-1.1
// docs/SameTickPrecedenceTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/Attack/BrawlerHitRoutingSystem.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/Attack/HitReaction.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/Attacks/Projectile/ProjectileHitDetectionSystem.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attacks/Radial/RadialHitDetectionSystem.h"
#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGSimulation/BodyId.h"
#include "OGSimulation/PhysicsBodyAdapter.h"
#include "OGSimulation/PhysicsBodyState.h"
#include "OGSimulation/SimulatableList.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SimulationObjectStorage.h"
#include "OGSimulation/SimulationTimeContext.h"
#include "OGSimulation/SpatialQueryAdapter.h"
#include "OGSimulation/SpatialQueryResult.h"
#include "OGSimulation/SystemsExecutor.h"
#include "../../BrawlerTestInputs.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace sameTickPrecedenceTests
{

constexpr float         kDt                   = 1.f / 60.f;
constexpr unsigned int  kTarget               = 3u;
constexpr std::uint32_t kTargetRoot           = 50u;
constexpr std::uint32_t kAttackerRootBase     = 60u;
constexpr std::uint32_t kRadialVolumeBase     = 70u;
constexpr std::uint32_t kProjectileVolumeBase = 80u;
constexpr std::uint32_t kProjectileBodyBase   = 90u;
constexpr float         kTargetDistance       = 1.5f;

const glm::vec2 kRightSwingStick(0.f, -1.f);
const glm::vec2 kLeftSwingStick(0.f, 1.f);

using Brawlers   = SimulatableList<SimulatableBrawler>;
using StaticData = simulatableBrawler::StaticData;

struct Physics
{
    glm::mat4 getBodyTransform(BodyId) const              { return glm::mat4(1.f); }
    void setBodyTransform(BodyId, const glm::mat4&)       {}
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
    bool overlapsTarget = true;

    SpatialQueryReport overlap(const std::vector<QueryVolumeId>& volumeIds) const
    {
        SpatialQueryReport report;
        const bool attackVolume = std::any_of(volumeIds.begin(), volumeIds.end(), [](const QueryVolumeId& v)
            { return v.value >= kRadialVolumeBase && v.value < kProjectileBodyBase; });
        if (!overlapsTarget || !attackVolume)
            return report;
        SpatialQueryHit body{};
        body.objectPosition   = glm::vec3(0.f, 0.f, -kTargetDistance);
        body.bodyId           = BodyId{ kTargetRoot };
        body.rootBodyId       = BodyId{ kTargetRoot };
        body.objectCategories = CollisionCategories::single(collisionCategory::body);
        report.hits.push_back(body);
        return report;
    }

    SweepHit sweep(QueryVolumeId, const glm::mat4&, const glm::vec3&) const { return SweepHit{}; }
    void setVolumeParentTransform(QueryVolumeId, const glm::mat4&) {}
    void enableShape(ShapeId)  {}
    void disableShape(ShapeId) {}
};
static_assert(SpatialQueryAdapter<Query>);

using Radial      = brawlerRadial::HitDetectionSystem<Physics, Query>;
using Projectile  = brawlerProjectile::HitDetectionSystem<Physics, Query>;
using ShippedExec = SimulationSystemsExecutor<Brawlers, StaticData, Radial, Projectile, brawlerHitRouting::System>;
using SwappedExec = SimulationSystemsExecutor<Brawlers, StaticData, Projectile, Radial, brawlerHitRouting::System>;

struct Swing
{
    unsigned int id = 0u;
    glm::vec2    stick{ 0.f };
};

struct Scene
{
    std::vector<Swing>        swings;
    std::vector<unsigned int> shooters;
    bool                      targetFlinching = false;
};

struct Outcome
{
    brawlerHitRouting::derivedState::InboundHit target{};
    std::size_t                     radialHits     = 0u;
    std::size_t                     projectileHits = 0u;
    bool                            reportsEmpty   = false;
    brawlerHitRouting::derivedState::InboundHit targetNextPass{};
    bool                            reportsEmptyNextPass = false;
};

inline bool sameSlice(const brawlerHitRouting::derivedState::InboundHit& a, const brawlerHitRouting::derivedState::InboundHit& b)
{
    return a.wasHitThisTick == b.wasHitThisTick
        && a.wasGuardBlockedThisTick == b.wasGuardBlockedThisTick
        && a.reactionKind == b.reactionKind
        && a.knockbackSpeed == b.knockbackSpeed
        && a.flinchDuration == b.flinchDuration
        && a.hitDirectionXY == b.hitDirectionXY
        && a.hitDirectionWorld == b.hitDirectionWorld;
}

inline bool everyReportEmpty(SimulationObjectStorage<SimulatableBrawler>& storage)
{
    bool empty = true;
    storage.forEachSimulatable<SimulatableBrawler>([&empty](unsigned int, SimulatableBrawler& brawler)
    {
        const auto& reported = brawler.getAllState().getDerivedState().get<brawlerHitRouting::derivedState::ReportedHits>();
        empty = empty && reported.events.empty() && !reported.attackerGuardBlocked;
    });
    return empty;
}

template <typename Exec>
Outcome run(const Scene& scene)
{
    StaticData staticData;
    staticData.m_movementStaticData.drivesBody = false;
    SimulationObjectStorage<SimulatableBrawler> storage;
    Physics phys;
    Query   query;
    Exec    exec(systemsFromServices, phys, query);
    const auto brawler = [&storage](unsigned int id) -> SimulatableBrawler& { return storage.get<SimulatableBrawler>(id); };

    std::vector<unsigned int> ids = { kTarget };
    for (const Swing& swing : scene.swings)
        ids.push_back(swing.id);
    for (const unsigned int shooter : scene.shooters)
        ids.push_back(shooter);
    for (const unsigned int id : ids)
    {
        storage.add<SimulatableBrawler>(id, SimulatableBrawler(staticData));
        brawler(id).setCharacterBindings({ BodyId{ id == kTarget ? kTargetRoot : kAttackerRootBase + id } });
    }
    for (const Swing& swing : scene.swings)
        brawler(swing.id).editPhysicsComposite().edit<dAttackRadialSimulation::PhysicsDeclaration>()
            .bindings.queryVolumeIds = { QueryVolumeId{ kRadialVolumeBase + swing.id } };
    for (const unsigned int shooter : scene.shooters)
    {
        auto& bindings = brawler(shooter).editPhysicsComposite()
            .edit<brawlerProjectileSimulation::PhysicsDeclaration<0>>().bindings;
        bindings.ownBodyId      = BodyId{ kProjectileBodyBase + shooter };
        bindings.parentBodyId   = BodyId{ kAttackerRootBase + shooter };
        bindings.queryVolumeIds = { QueryVolumeId{ kProjectileVolumeBase + shooter } };
    }
    for (const unsigned int id : ids)
        exec.notifyCharacterRegistered(id, storage, staticData, /*isAuthority*/ true);

    query.overlapsTarget = false;
    for (std::uint32_t tick = 0u; tick < 2u; ++tick)
    {
        const SimulationTimeStep step(tick, false, false, false, kDt);
        exec.firePreIntegrate(step, storage, staticData, true);
        for (const Swing& swing : scene.swings)
        {
            const glm::vec2 stick = tick == 0u ? swing.stick : glm::vec2(0.f);
            brawler(swing.id).integrate(step,
                brawlerTestInputs::make({ .aimDirection       = glm::vec3(0.f, 0.f, -1.f),
                                          .attackLeft         = tick == 0u,
                                          .moveStick          = stick,
                                          .moveDirectionWorld = simFrame::fromForwardRight(stick, 0.f),
                                          .flags              = 0u }),
                phys, query, staticData);
        }
    }
    query.overlapsTarget = true;
    for (const unsigned int shooter : scene.shooters)
    {
        auto& slot = brawler(shooter).editAllState().editState().edit<brawlerProjectileSimulation::State>().slots[0];
        slot.spawnTick = 2u;
        slot.spawnDir  = glm::vec3(0.f, 0.f, -1.f);
    }
    if (scene.targetFlinching)
        brawler(kTarget).editAllState().editState().edit<dAttackMachineSimulation::State>().m_currentState =
            DAttackState::HitFlinch;

    exec.firePreIntegrate(SimulationTimeStep(2u, false, false, false, kDt), storage, staticData, true);

    Outcome outcome;
    outcome.target = brawler(kTarget).getAllState().getDerivedState().get<brawlerHitRouting::derivedState::InboundHit>();
    for (const Swing& swing : scene.swings)
        outcome.radialHits += brawler(swing.id).getAllState().getDerivedState()
            .get<dAttackRadialSimulation::DerivedState>().getHitsThisTick().size();
    for (const unsigned int shooter : scene.shooters)
        outcome.projectileHits += brawler(shooter).getAllState().getDerivedState()
            .get<brawlerProjectileSimulation::DerivedState>().detectedThisTick[0].outcome
                == brawlerProjectileSimulation::SlotOutcome::Hit ? 1u : 0u;
    outcome.reportsEmpty = everyReportEmpty(storage);

    query.overlapsTarget = false;
    exec.firePreIntegrate(SimulationTimeStep(3u, false, false, false, kDt), storage, staticData, true);
    outcome.targetNextPass       = brawler(kTarget).getAllState().getDerivedState().get<brawlerHitRouting::derivedState::InboundHit>();
    outcome.reportsEmptyNextPass = everyReportEmpty(storage);
    return outcome;
}

inline Scene swingAndShot()
{
    return Scene{ { { 2u, kRightSwingStick } }, { 1u }, false };
}

inline Scene twoSwings()
{
    return Scene{ { { 1u, kLeftSwingStick }, { 2u, kRightSwingStick } }, {}, false };
}

inline Scene shotOnAFlinchingTarget()
{
    return Scene{ {}, { 1u }, true };
}

template <typename Exec>
void checkSwingAndShot()
{
    const Outcome both     = run<Exec>(swingAndShot());
    const Outcome swingOnly = run<Exec>(Scene{ { { 2u, kRightSwingStick } }, {}, false });
    const Outcome shotOnly  = run<Exec>(Scene{ {}, { 1u }, false });
    REQUIRE(both.radialHits == 1u);
    REQUIRE(both.projectileHits == 1u);
    REQUIRE(swingOnly.target.wasHitThisTick);
    REQUIRE(shotOnly.target.wasHitThisTick);
    REQUIRE_FALSE(sameSlice(swingOnly.target, shotOnly.target));
    CHECK(sameSlice(both.target, shotOnly.target));
    CHECK_FALSE(sameSlice(both.target, swingOnly.target));
    CHECK(both.target.reactionKind == StaticData{}.m_projectileHitReaction.kind);
}

template <typename Exec>
void checkTwoSwings()
{
    const Outcome both      = run<Exec>(twoSwings());
    const Outcome lowerOnly  = run<Exec>(Scene{ { { 1u, kLeftSwingStick } }, {}, false });
    const Outcome higherOnly = run<Exec>(Scene{ { { 2u, kRightSwingStick } }, {}, false });
    REQUIRE(both.radialHits == 2u);
    REQUIRE(lowerOnly.target.wasHitThisTick);
    REQUIRE(higherOnly.target.wasHitThisTick);
    REQUIRE_FALSE(sameSlice(lowerOnly.target, higherOnly.target));
    CHECK(sameSlice(both.target, higherOnly.target));
}

template <typename Exec>
void checkShotOnAFlinchingTarget()
{
    const StaticData staticData;
    const Outcome flinching = run<Exec>(shotOnAFlinchingTarget());
    const Outcome idle      = run<Exec>(Scene{ {}, { 1u }, false });
    REQUIRE(flinching.projectileHits == 1u);
    REQUIRE(staticData.m_projectileHitOnFlinchReaction.kind != staticData.m_projectileHitReaction.kind);
    CHECK(flinching.target.wasHitThisTick);
    CHECK(flinching.target.reactionKind == staticData.m_projectileHitOnFlinchReaction.kind);
    CHECK(flinching.target.knockbackSpeed == staticData.m_projectileHitOnFlinchReaction.knockbackSpeed);
    CHECK(idle.target.reactionKind == staticData.m_projectileHitReaction.kind);
}

TEST_CASE("DAttack.SameTickPrecedence.ASwingAndAShotOnOneTickTakeTheShot", "[DAttack][SameTickPrecedence]")
{
    checkSwingAndShot<ShippedExec>();
}

TEST_CASE("DAttack.SameTickPrecedence.TwoSwingsOnOneTickTakeTheHigherAttackerId", "[DAttack][SameTickPrecedence]")
{
    checkTwoSwings<ShippedExec>();
}

TEST_CASE("DAttack.SameTickPrecedence.AShotOnATargetFlinchingAtTheStartOfTheTickTakesTheOnFlinchRow", "[DAttack][SameTickPrecedence]")
{
    checkShotOnAFlinchingTarget<ShippedExec>();
}

TEST_CASE("DAttack.SameTickPrecedence.TheDetectionSystemsInTheOtherOrderGiveTheSameReactions", "[DAttack][SameTickPrecedence]")
{
    checkSwingAndShot<SwappedExec>();
    checkTwoSwings<SwappedExec>();
    checkShotOnAFlinchingTarget<SwappedExec>();
    for (const Scene& scene : { swingAndShot(), twoSwings(), shotOnAFlinchingTarget() })
    {
        const Outcome shipped = run<ShippedExec>(scene);
        const Outcome swapped = run<SwappedExec>(scene);
        CHECK(sameSlice(shipped.target, swapped.target));
        CHECK(sameSlice(shipped.targetNextPass, swapped.targetNextPass));
    }
}

TEST_CASE("DAttack.SameTickPrecedence.EveryReportIsEmptyAfterThePass", "[DAttack][SameTickPrecedence]")
{
    const Outcome outcome = run<ShippedExec>(swingAndShot());
    REQUIRE(outcome.target.wasHitThisTick);
    CHECK(outcome.reportsEmpty);
    CHECK_FALSE(outcome.targetNextPass.wasHitThisTick);
    CHECK(outcome.reportsEmptyNextPass);
}

} // namespace sameTickPrecedenceTests

#endif // WITH_LOW_LEVEL_TESTS
