// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

#include "OGBrawler/BrawlerComposition.h"

#include "catch_amalgamated.hpp"

#include "OGBrawler/BrawlerSessionGame.h"
#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/StaticGeometry.h"
#include "OGSimulationJolt/JoltPhysicsBodyAdapter.h"
#include "OGSimulationJolt/JoltRuntime.h"
#include "OGSimulationJolt/JoltSpatialQueryAdapter.h"
#include "OGSimulationJolt/JoltTickWorldHost.h"
#include "OGSimulationJolt/JoltWorld.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <type_traits>
#include <vector>

namespace brawlerCompositionTest
{
struct JoltEngineTraits
{
	using BodyAdapter  = JoltPhysicsBodyAdapter;
	using QueryAdapter = JoltSpatialQueryAdapter;
};

using Composition = BrawlerComposition<JoltEngineTraits>;

static_assert(std::is_same_v<Composition::Systems,
	SystemList<brawlerRadial::HitDetectionSystem<JoltPhysicsBodyAdapter, JoltSpatialQueryAdapter>,
		brawlerProjectile::HitDetectionSystem<JoltPhysicsBodyAdapter, JoltSpatialQueryAdapter>, brawlerHitRouting::System,
		brawlerRingout::ScoreSystem, brawlerRingout::RespawnSlotSystem>>,
	"BrawlerComposition over a non-Unreal engine traits type builds the brawler's five systems over that type's adapters. "
	"This is the systems list's one pin, for every engine: firing order is template order, so the list is the order the "
	"systems fire in, and a system added, removed or reordered edits this list. Unreal's BrawlerCompositionUImpl.h "
	"repeated it in two asserts until og-brawler-feature-separation task G2c deleted them.");
static_assert(std::is_same_v<Composition::IntegrationExec,
	SimulationIntegrationExecutor<simulatableBrawler::StaticData, JoltPhysicsBodyAdapter, JoltSpatialQueryAdapter,
		SimulatableBrawler>>,
	"BrawlerComposition over a non-Unreal engine traits type builds its integration executor over that type's adapters");

inline constexpr uint32_t kMappedCategories = (1u << collisionCategory::body) | (1u << collisionCategory::guard)
	| (1u << collisionCategory::queryRouting) | (1u << collisionCategory::projectile) | (1u << collisionCategory::world)
	| (1u << collisionCategory::character);

inline void logJoltProblems(const char* line)
{
	if (std::strncmp(line, "JoltRuntime: ", 13) != 0)
		std::fprintf(stderr, "%s\n", line);
}

struct RuntimeLease
{
	RuntimeLease() : runtime(JoltRuntime::acquire(&logJoltProblems)) {}
	~RuntimeLease() { JoltRuntime::release(); }
	RuntimeLease(const RuntimeLease&) = delete;
	RuntimeLease& operator=(const RuntimeLease&) = delete;

	JoltRuntime& runtime;
};
} // namespace brawlerCompositionTest

TEST_CASE("BrawlerComposition.ItsSystemsExecutorIsEmplacedOverJoltAdaptersWithoutUnreal", "[SimulatableBrawler]")
{
	using namespace brawlerCompositionTest;

	RuntimeLease lease;
	JoltWorldAccessScope accessScope;
	const std::vector<SlotBodyTemplate> slotTemplate = joltTickWorldHost::slotTemplateOf<SimulatableBrawler>();
	const StaticWorldDescription noStatics{};
	JoltWorld world(lease.runtime,
		joltTickWorldHost::stepWorldConfigOf(slotTemplate, noStatics, noStatics, 0u,
			simFrame::withHeight(glm::vec3(0.f), -9.8f)),
		&logJoltProblems);
	JoltPhysicsBodyAdapter bodies(world);
	JoltSpatialQueryAdapter query(world, &logJoltProblems, JoltSpatialQueryConfig{ kMappedCategories });

	std::optional<Composition::SystemsExec> systems;
	BrawlerSessionGame::emplaceSystems<Composition>(systems, bodies, query);

	REQUIRE(systems.has_value());
	using RadialDetection     = brawlerRadial::HitDetectionSystem<JoltPhysicsBodyAdapter, JoltSpatialQueryAdapter>;
	using ProjectileDetection = brawlerProjectile::HitDetectionSystem<JoltPhysicsBodyAdapter, JoltSpatialQueryAdapter>;
	CHECK(&systems->get<RadialDetection>().physicsAdapter() == &bodies);
	CHECK(&systems->get<RadialDetection>().queryAdapter() == &query);
	CHECK(&systems->get<ProjectileDetection>().physicsAdapter() == &bodies);
	CHECK(&systems->get<ProjectileDetection>().queryAdapter() == &query);
	CHECK_FALSE(systems->get<brawlerRingout::ScoreSystem>().hasScoreEntry(1u));
}

#endif // WITH_LOW_LEVEL_TESTS
