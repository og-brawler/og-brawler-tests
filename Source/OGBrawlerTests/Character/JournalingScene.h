#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/JournalingAdapter-rationale.md

#include "JournalingAdapter.h"

#include "../GoldenTrace/GoldenTraceCoreScenario.h"
#include "../GoldenTrace/GoldenTraceInteractionScenario.h"
#include "../GoldenTrace/GoldenTraceProjectileScenario.h"
#include "../GoldenTrace/GoldenTraceRadialScenario.h"
#include "../GoldenTrace/GoldenTraceScenario.h"
#include "../GoldenTrace/GoldenTraceScene.h"
#include "../GoldenTrace/GoldenTraceSlopeScenario.h"

#include "OGSimulation/CorrectionStateBufferCodec.h"
#include "OGSimulation/SimulationComposite.h"

#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

namespace callJournal
{

using Phys = JournalingPhysicsAdapter<JoltPhysicsBodyAdapter>;
using Query = JournalingQueryAdapter<JoltSpatialQueryAdapter>;

static_assert(PhysicsBodyAdapter<Phys> && PhysicsBodyPoseWriter<Phys>,
    "the journaling physics adapter models what the Jolt adapter models, so the executor takes the same paths through it");
static_assert(SpatialQueryAdapter<Query>, "the journaling query adapter models og-simulation's SpatialQueryAdapter");

struct FlatScenario
{
    static constexpr const char* kGenerator = "CallJournal.Flat";
    static constexpr float kDtSeconds = goldenTraceScenario::kDtSeconds;
    static constexpr uint32_t kScenarioTicks = goldenTraceScenario::kScenarioTicks;

    static bool isSampleTick(uint32_t tick) { return goldenTraceScenario::isSampleTick(tick); }
    static StaticWorldDescription statics() { return goldenTraceScenario::arenaStatics(); }
    static simulatableBrawler::StaticData staticData(float gravityScale) { return goldenTraceScenario::scenarioStaticData(gravityScale); }
    static simulatableBrawler::PlayerInput inputAt(unsigned int characterId, uint32_t tick)
    {
        return goldenTraceScenario::inputAt(characterId, tick);
    }

    static constexpr goldenTraceScene::Character kCharacters[] = {
        { goldenTraceScenario::kCharacterA, goldenTraceScenario::kSlotA, "A.", goldenTraceScenario::kSpawnA },
        { goldenTraceScenario::kCharacterB, goldenTraceScenario::kSlotB, "B.", goldenTraceScenario::kSpawnB } };
    static constexpr goldenTraceScene::SpawnPoint kSpawnTable[] = { { goldenTraceScenario::kSlotA, goldenTraceScenario::kSpawnA },
        { goldenTraceScenario::kSlotB, goldenTraceScenario::kRespawnB } };

    static std::span<const goldenTraceScene::Character> characters() { return kCharacters; }
    static std::span<const goldenTraceScene::SpawnPoint> spawnTable() { return kSpawnTable; }
    static std::span<const goldenTraceScene::Teleport> teleports() { return {}; }
};

static_assert(goldenTraceScene::Scenario<FlatScenario>, "the journal's flat scenario is a goldenTraceScene scenario");

using SlopeScenario = goldenTraceSlopeScenario::Scenario;
using CoreScenario = goldenTraceCoreScenario::Scenario;
using RadialScenario = goldenTraceRadialScenario::Scenario;
using ProjectileScenario = goldenTraceProjectileScenario::Scenario;
using InteractionScenario = goldenTraceInteractionScenario::Scenario;

template <goldenTraceScene::Scenario ScenarioT>
struct Scene
{
    using Executor = SimulationIntegrationExecutor<simulatableBrawler::StaticData, Phys, Query, SimulatableBrawler>;
    using HitDetection = brawlerHitDetection::System<Phys, Query>;
    using SystemsExec = SimulationSystemsExecutor<SimulatableList<SimulatableBrawler>, simulatableBrawler::StaticData, HitDetection,
        brawlerHitRouting::System, brawlerRingout::ScoreSystem, brawlerRingout::RespawnSlotSystem>;

    static_assert(brawlerHitDetection::firesBefore<SystemsExec, HitDetection, brawlerHitRouting::System>,
        "the journaling scene fires the hit detector before hit routing, as goldenTraceScene::Scene does");

    Scene()
        : staticData(ScenarioT::staticData(1.f))
        , slotTemplate(joltTickWorldHost::slotTemplateOf<SimulatableBrawler>())
        , queryableStatics(ScenarioT::statics())
        , world(lease.runtime,
              joltTickWorldHost::stepWorldConfigOf(slotTemplate, queryableStatics, physicsOnlyStatics, 0u,
                  simFrame::withHeight(glm::vec3(0.f), staticData.m_movementStaticData.gravity)),
              &goldenTraceScene::logJoltProblems)
        , staticBodies(joltTickWorldHost::buildStatics(world, queryableStatics, physicsOnlyStatics, &goldenTraceScene::logJoltProblems))
        , bodies(world)
        , query(world, &goldenTraceScene::logJoltProblems, JoltSpatialQueryConfig{ goldenTraceScene::kMappedCategories })
        , journaling(bodies, query)
        , systems(std::piecewise_construct, HitDetection(journaling.physics, journaling.query), brawlerHitRouting::System{},
              brawlerRingout::ScoreSystem{}, brawlerRingout::RespawnSlotSystem{})
        , executor(storage, staticData, journaling.physics, journaling.query)
    {
        if constexpr (requires { ScenarioT::configureStaticData(staticData); })
            ScenarioT::configureStaticData(staticData);
        query.excludeStaticBodiesFromQueries(staticBodies.physicsOnly);
        for (const goldenTraceScene::SpawnPoint& spawnPoint : ScenarioT::spawnTable())
            staticData.m_ringoutStaticData.spawnPoints[spawnPoint.slot] = spawnPoint.point;
        for (const goldenTraceScene::Character& character : ScenarioT::characters())
            registerCharacter(character.id, character.slot, character.spawn);
    }

    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    void registerCharacter(unsigned int id, uint32_t slot, const glm::vec3& spawn)
    {
        SimulatableBrawler brawler(staticData);
        JoltPhysicsFactory factory(bodies, slotTemplate, slot, id, JoltPhysicsFactoryOptions{},
            [this](BodyId body, uint32_t shapeIndex, std::optional<BodyId> rootBodyId)
            {
                return query.registerShape(body, shapeIndex, rootBodyId);
            });
        const BodyId parentBodyId = factory.parentBodyId();
        brawler.editPhysicsComposite().forEach([&](auto& decl)
        {
            using D = std::decay_t<decltype(decl)>;
            const auto& subStaticData = D::staticDataOf(staticData);
            auto created = factory.createPhysicalObject(D::descriptor(), D::name);
            decl.bindings.ownBodyId = created.bodyId;
            decl.bindings.parentBodyId = parentBodyId;
            decl.bindings.attachmentOffset = D::attachmentOffset(subStaticData);
            decl.bindings.shapeIds = std::move(created.shapeIds);
            for (const auto& volume : D::queryVolumes(subStaticData))
                decl.bindings.queryVolumeIds.push_back(query.registerVolume(volume, parentBodyId));
        });

        const BodyId capsuleBodyId = brawler.getPhysicsComposite().get<brawlerMovementSimulation::PhysicsDeclaration>().bindings.ownBodyId;
        OG_CHECK(capsuleBodyId == parentBodyId, "journaling scene: the movement declaration's body must be the slot's root capsule");
        brawler.setCharacterBindings({ capsuleBodyId });
        auto& movementIc = brawler.editAllState().editState().edit<brawlerMovementSimulation::InitialConditions>();
        movementIc.teleportPending = 1u;
        movementIc.teleportPos = spawn;
        brawler.editAllState().editState().edit<brawlerRingout::InitialConditions>().spawnSlot = spawnSlots.acquire(id);

        storage.add<SimulatableBrawler>(id, std::move(brawler));
        systems.notifyCharacterRegistered(id, storage, staticData, /*isAuthority*/ true);
        occupancy.occupied.set(slot);
        world.applyBodySlotOccupancy(occupancy);
    }

    void applyTeleports(uint32_t tick)
    {
        for (const goldenTraceScene::Teleport& teleport : ScenarioT::teleports())
        {
            if (teleport.tick != tick)
                continue;
            auto& movementIc = storage.get<SimulatableBrawler>(teleport.characterId)
                                   .editAllState()
                                   .editState()
                                   .edit<brawlerMovementSimulation::InitialConditions>();
            movementIc.teleportPending = 1u;
            movementIc.teleportPos = teleport.to;
        }
    }

    void step(uint32_t tick)
    {
        journaling.journal.beginTick(tick);
        applyTeleports(tick);
        const SimulationTimeStep timeStep(tick, /*isResimulating*/ false, StepKind::Normal, ScenarioT::kDtSeconds);
        typename Executor::ResolvedInputsType inputs;
        auto& byId = std::get<std::unordered_map<unsigned int, simulatableBrawler::PlayerInput>>(inputs);
        for (const goldenTraceScene::Character& character : ScenarioT::characters())
            byId.emplace(character.id, ScenarioT::inputAt(character.id, tick));
        systems.firePreIntegrate(timeStep, storage, staticData, /*isAuthority*/ true);
        executor.integrateAll(timeStep, inputs);
        systems.firePostIntegrate(timeStep, storage, staticData, /*isAuthority*/ true);
        world.step(ScenarioT::kDtSeconds);
        executor.captureBodyStatesAll();
    }

    goldenTraceScene::RuntimeLease lease;
    JoltWorldAccessScope accessScope;
    simulatableBrawler::StaticData staticData;
    std::vector<SlotBodyTemplate> slotTemplate;
    StaticWorldDescription queryableStatics;
    StaticWorldDescription physicsOnlyStatics;
    JoltWorld world;
    JoltTickStaticBodies staticBodies;
    JoltPhysicsBodyAdapter bodies;
    JoltSpatialQueryAdapter query;
    JournalingAdapter<JoltPhysicsBodyAdapter, JoltSpatialQueryAdapter> journaling;
    goldenTraceScene::Storage storage;
    SystemsExec systems;
    Executor executor;
    BodySlotOccupancy occupancy;
    brawlerRingout::SpawnSlotAllocator spawnSlots;
};

struct ByteSink
{
    std::vector<std::uint8_t> bytes;

    template <typename T>
    void writeToBuffer(std::uint32_t offset, const T& value)
    {
        if (bytes.size() < offset + sizeof(T))
            bytes.resize(offset + sizeof(T), 0xCDu);
        std::memcpy(bytes.data() + offset, &value, sizeof(T));
    }

    template <typename T>
    T readFromBuffer(std::uint32_t offset) const
    {
        T value;
        std::memcpy(&value, bytes.data() + offset, sizeof(T));
        return value;
    }
};

template <typename SceneT, typename ScenarioT>
std::vector<std::uint8_t> stateBytesOf(const SceneT& scene)
{
    std::vector<std::uint8_t> all;
    for (const goldenTraceScene::Character& character : ScenarioT::characters())
    {
        ByteSink sink;
        const std::uint32_t written = writeCompositeToSyncedBuffer(
            scene.storage.template get<SimulatableBrawler>(character.id).getAllState().getState(), sink, 0u);
        all.insert(all.end(), sink.bytes.begin(), sink.bytes.begin() + written);
    }
    return all;
}

} // namespace callJournal
