// SPDX-License-Identifier: BUSL-1.1
// docs/InteractionHitDetectionSystemsTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/Attack/BrawlerHitRoutingSystem.h"
#include "OGBrawler/Attacks/Radial/RadialHitDetectionSystem.h"
#include "OGBrawler/Attacks/Projectile/ProjectileHitDetectionSystem.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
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
namespace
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
} // namespace melee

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

} // namespace
} // namespace hitDetectionSystemsTests

#endif // WITH_LOW_LEVEL_TESTS
