// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

// ============================================================================
// TAGS: `[SimulatableBrawler]` is in the `[@og]` whitelist (OgTagAliases.cpp); `[HitDetection]`
// is NOT, and a case carrying only it would pass on a direct call and never run under `[@og]`.
// ============================================================================

#include "catch_amalgamated.hpp"

#include "OGBrawler/Attacks/Radial/RadialHitDetectionSystem.h"
#include "OGBrawler/Attacks/Projectile/ProjectileHitDetectionSystem.h"
#include "OGBrawler/Attack/BrawlerHitRoutingSystem.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGSimulation/SimulationObjectStorage.h"
#include "OGSimulation/SimulatableList.h"
#include "OGSimulation/StorageView.h"
#include "OGSimulation/SystemsExecutor.h"
#include "OGSimulation/SimulationTimeContext.h"
#include "OGSimulation/PhysicsBodyAdapter.h"
#include "OGSimulation/SpatialQueryAdapter.h"
#include "OGSimulation/PhysicsBodyState.h"
#include "OGSimulation/QueryGeometry.h"
#include "OGSimulation/SpatialQueryResult.h"
#include "OGSimulation/SimulationSerialization.h"
#include "OGSimulation/SimulationFrame.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "glm/geometric.hpp"
#include "glm/gtc/matrix_transform.hpp"

namespace hitDetectionTests
{
namespace
{

constexpr float kDt = 1.f / 60.f;

constexpr std::uint32_t kAttackerRoot     = 20u;
constexpr std::uint32_t kTargetRoot       = 21u;
constexpr std::uint32_t kTargetGuardBody  = 22u;
constexpr std::uint32_t kTargetGuardShape = 23u;
constexpr std::uint32_t kRadialVolume     = 7u;

// The attacker's weapon sits at the origin (identity transform); the target 150 cm out along
// +X is inside the production annulus (inner 90, outer 300) and on the swing plane.
constexpr float kTargetDistance = 1.5f;


struct OrderSwapPhysics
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

static_assert(PhysicsBodyAdapter<OrderSwapPhysics>);

struct OrderSwapQuery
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

static_assert(SpatialQueryAdapter<OrderSwapQuery>);


using Detection = brawlerRadial::HitDetectionSystem<OrderSwapPhysics, OrderSwapQuery>;

} // namespace

} // namespace hitDetectionTests

using namespace hitDetectionTests;

// ---------------------------------------------------------------------------
// The order the composition ships (BrawlerComposition::Systems): each detection system before routing.
// [og-brawler-feature-separation P5] og-sim checks each system's declared reads and writes when an executor is
// instantiated: each detection system writes ReportedHits, which routing's pre hook owns, so this case is a
// build; a list with routing before a detection system (EXECUTION ORDER VIOLATION) and a list without routing
// (UNOWNED EXTERNAL REF) are refused at compile time. Until P5 each detection system declared its order before
// routing, and routing's presence, in aliases of its own.
// ---------------------------------------------------------------------------
TEST_CASE("HitDetection.TheShippedSystemsOrderBuilds",
          "[SimulatableBrawler][HitDetection]")
{
    using L  = SimulatableList<SimulatableBrawler>;
    using SD = simulatableBrawler::StaticData;
    using Shipped = SimulationSystemsExecutor<L, SD, Detection,
        brawlerProjectile::HitDetectionSystem<OrderSwapPhysics, OrderSwapQuery>, brawlerHitRouting::System>;

    STATIC_REQUIRE(sizeof(Shipped) > 0u);
}

#endif // WITH_LOW_LEVEL_TESTS
