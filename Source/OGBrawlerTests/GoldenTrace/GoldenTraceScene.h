#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/GoldenTraceScene-rationale.md

#include "catch_amalgamated.hpp"

#include "GoldenTraceFormat.h"

#include "OGSimulationJolt/JoltPhysicsBodyAdapter.h"
#include "OGSimulationJolt/JoltPhysicsFactory.h"
#include "OGSimulationJolt/JoltRuntime.h"
#include "OGSimulationJolt/JoltSpatialQueryAdapter.h"
#include "OGSimulationJolt/JoltTickWorldHost.h"
#include "OGSimulationJolt/JoltWorld.h"

#include "OGSimulation/BodySlotOccupancy.h"
#include "OGSimulation/SimulatableList.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SimulationIntegrationExecutor.h"
#include "OGSimulation/SimulationObjectStorage.h"
#include "OGSimulation/SimulationTimeContext.h"
#include "OGSimulation/StaticGeometry.h"
#include "OGSimulation/SystemsExecutor.h"

#include "OGBrawler/BrawlerComposition.h"
#include "OGBrawler/Attack/BrawlerHitRoutingSystem.h"
#include "OGBrawler/BrawlerRingoutRespawnSystem.h"
#include "OGBrawler/BrawlerRingoutScoreSystem.h"
#include "OGBrawler/BrawlerRingoutSimulation.h"
#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <concepts>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace goldenTraceScene
{

struct Character
{
    unsigned int id = 0u;
    uint32_t slot = 0u;
    const char* prefix = "";
    glm::vec3 spawn = glm::vec3(0.f);
};

struct SpawnPoint
{
    uint32_t slot = 0u;
    glm::vec3 point = glm::vec3(0.f);
};

struct Teleport
{
    unsigned int characterId = 0u;
    uint32_t tick = 0u;
    glm::vec3 to = glm::vec3(0.f);
};

template <typename ScenarioT>
concept Scenario = requires(unsigned int id, uint32_t tick, float gravityScale) {
    { ScenarioT::kGenerator } -> std::convertible_to<const char*>;
    { ScenarioT::kDtSeconds } -> std::convertible_to<float>;
    { ScenarioT::kScenarioTicks } -> std::convertible_to<uint32_t>;
    { ScenarioT::isSampleTick(tick) } -> std::same_as<bool>;
    { ScenarioT::statics() } -> std::same_as<StaticWorldDescription>;
    { ScenarioT::staticData(gravityScale) } -> std::same_as<simulatableBrawler::StaticData>;
    { ScenarioT::inputAt(id, tick) } -> std::same_as<simulatableBrawler::PlayerInput>;
    { ScenarioT::characters() } -> std::same_as<std::span<const Character>>;
    { ScenarioT::spawnTable() } -> std::same_as<std::span<const SpawnPoint>>;
    { ScenarioT::teleports() } -> std::same_as<std::span<const Teleport>>;
};

using Storage = SimulationObjectStorage<SimulatableBrawler>;
using Executor = SimulationIntegrationExecutor<simulatableBrawler::StaticData, JoltPhysicsBodyAdapter, JoltSpatialQueryAdapter,
    SimulatableBrawler>;
struct JoltAdapters
{
    using BodyAdapter  = JoltPhysicsBodyAdapter;
    using QueryAdapter = JoltSpatialQueryAdapter;
};
using SystemsExec = BrawlerComposition<JoltAdapters>::SystemsExec;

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

inline glm::vec3 nudged(glm::vec3 point, unsigned int characterId, const std::optional<goldenTrace::Nudge>& nudge)
{
    if (nudge.has_value() && nudge->characterId == characterId)
    {
        float& component = point[static_cast<glm::length_t>(nudge->component)];
        component = std::nextafter(component, nudge->direction > 0 ? std::numeric_limits<float>::infinity()
                                                                   : -std::numeric_limits<float>::infinity());
    }
    return point;
}

template <typename OwnerT>
concept DeclaresOwnerLog = requires { typename OwnerT::Log; };

template <typename OwnerT>
struct OwnerLogs
{
};

template <DeclaresOwnerLog OwnerT>
struct OwnerLogs<OwnerT>
{
    std::unordered_map<unsigned int, typename OwnerT::Log> byId;
};

template <typename... Owners>
struct OwnerLogSet : OwnerLogs<Owners>...
{
};

template <typename OwnerT, typename SceneT>
concept FieldOwner = requires(const SceneT& scene, goldenTrace::Recorder& recorder, const std::string& prefix, unsigned int id) {
    { OwnerT::template record<SceneT>(scene, recorder, prefix, id) } -> std::same_as<void>;
} && (!DeclaresOwnerLog<OwnerT> || requires(const SceneT& scene, typename OwnerT::Log& log, unsigned int id, uint32_t tick) {
    { OwnerT::template note<SceneT>(scene, log, id, tick) } -> std::same_as<void>;
});

template <typename DeclarationT, typename StateT>
void recordDeclaredBody(goldenTrace::Recorder& recorder, const std::string& prefix, const StateT& state)
{
    const PhysicsBodyState body = static_cast<PhysicsBodyState>(DeclarationT::bodyStateOf(state.template get<typename DeclarationT::StateType>()));
    const std::string field = prefix + "body." + DeclarationT::name;
    recorder.position(field + ".position", body.position);
    recorder.rotation(field + ".rotation", body.rotation);
    recorder.position(field + ".linearVelocity", body.linearVelocity);
    recorder.axial(field + ".angularVelocity", body.angularVelocity);
}

template <typename StateT, typename... DeclarationTs>
void recordDeclaredBodies(goldenTrace::Recorder& recorder, const std::string& prefix, const StateT& state, PhysicsDeclarationList<DeclarationTs...>)
{
    (recordDeclaredBody<DeclarationTs>(recorder, prefix, state), ...);
}

template <typename SubSimulationT, typename StateT>
void recordBodiesOf(goldenTrace::Recorder& recorder, const std::string& prefix, const StateT& state)
{
    recordDeclaredBodies(recorder, prefix, state, typename SubSimulationT::PhysicsDeclarations{});
}

template <Scenario ScenarioT, typename... Owners>
struct Scene
{
    explicit Scene(std::optional<goldenTrace::Nudge> nudge, float gravityScale)
        : staticData(ScenarioT::staticData(gravityScale))
        , slotTemplate(joltTickWorldHost::slotTemplateOf<SimulatableBrawler>())
        , queryableStatics(ScenarioT::statics())
        , world(lease.runtime,
              joltTickWorldHost::stepWorldConfigOf(slotTemplate, queryableStatics, physicsOnlyStatics, 0u,
                  simFrame::withHeight(glm::vec3(0.f), staticData.m_movementStaticData.gravity)),
              &logJoltProblems)
        , staticBodies(joltTickWorldHost::buildStatics(world, queryableStatics, physicsOnlyStatics, &logJoltProblems))
        , bodies(world)
        , query(world, &logJoltProblems, JoltSpatialQueryConfig{ kMappedCategories })
        , systems(systemsFromServices, bodies, query)
        , executor(storage, staticData, bodies, query)
    {
        if constexpr (requires { ScenarioT::configureStaticData(staticData); })
            ScenarioT::configureStaticData(staticData);
        query.excludeStaticBodiesFromQueries(staticBodies.physicsOnly);
        for (const SpawnPoint& spawnPoint : ScenarioT::spawnTable())
            staticData.m_ringoutStaticData.spawnPoints[spawnPoint.slot] = spawnPoint.point;
        for (const Character& character : ScenarioT::characters())
        {
            (addLogOf<Owners>(character.id), ...);
            registerCharacter(character.id, character.slot, nudged(character.spawn, character.id, nudge));
        }
    }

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
        OG_CHECK(capsuleBodyId == parentBodyId, "golden harness: the movement declaration's body must be the slot's root capsule");
        brawler.setCharacterBindings({ capsuleBodyId });
        auto& movementIc = brawler.editAllState().editState().edit<brawlerMovementSimulation::InitialConditions>();
        movementIc.teleportPending = 1u;
        movementIc.teleportPos = spawn;
        brawler.editAllState().editState().edit<brawlerRingout::InitialConditions>().spawnSlot = spawnSlots.acquire(id);
        characterIdByRootBodyId[capsuleBodyId.value] = id;

        storage.add<SimulatableBrawler>(id, std::move(brawler));
        systems.notifyCharacterRegistered(id, storage, staticData, /*isAuthority*/ true);
        occupancy.occupied.set(slot);
        world.applyBodySlotOccupancy(occupancy);
    }

    void applyTeleports(uint32_t tick)
    {
        for (const Teleport& teleport : ScenarioT::teleports())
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
        applyTeleports(tick);
        const SimulationTimeStep timeStep(tick, /*isResimulating*/ false, StepKind::Normal, ScenarioT::kDtSeconds);
        Executor::ResolvedInputsType inputs;
        auto& byId = std::get<std::unordered_map<unsigned int, simulatableBrawler::PlayerInput>>(inputs);
        for (const Character& character : ScenarioT::characters())
            byId.emplace(character.id, ScenarioT::inputAt(character.id, tick));
        systems.firePreIntegrate(timeStep, storage, staticData, /*isAuthority*/ true);
        noteOwners(tick);
        executor.integrateAll(timeStep, inputs);
        systems.firePostIntegrate(timeStep, storage, staticData, /*isAuthority*/ true);
        world.step(ScenarioT::kDtSeconds);
        executor.captureBodyStatesAll();
    }

    void noteOwners(uint32_t tick)
    {
        static_assert((FieldOwner<Owners, Scene> && ...),
            "goldenTraceScene::Scene::noteOwners: every owner declares template <class SceneT> static void record(const SceneT& scene, "
            "goldenTrace::Recorder& recorder, const std::string& prefix, unsigned int id); an owner that declares a per-character "
            "Log also declares template <class SceneT> static void note(const SceneT& scene, Log& log, unsigned int id, uint32_t tick)");
        if constexpr ((FieldOwner<Owners, Scene> && ...))
            for (const Character& character : ScenarioT::characters())
                (noteOwner<Owners>(character.id, tick), ...);
    }

    template <typename OwnerT>
    void noteOwner(unsigned int id, uint32_t tick)
    {
        if constexpr (DeclaresOwnerLog<OwnerT>)
            OwnerT::template note<Scene>(*this, static_cast<OwnerLogs<OwnerT>&>(ownerLogs).byId[id], id, tick);
    }

    template <typename OwnerT>
    void addLogOf(unsigned int id)
    {
        if constexpr (DeclaresOwnerLog<OwnerT>)
            static_cast<OwnerLogs<OwnerT>&>(ownerLogs).byId.emplace(id, typename OwnerT::Log{});
    }

    template <typename OwnerT>
    decltype(auto) logOf(unsigned int id) const
    {
        static_assert((std::same_as<OwnerT, Owners> || ...),
            "goldenTraceScene::Scene::logOf: the owner is not one of the scene's; name it in goldenTraceScene::Scene<ScenarioT, Owners...>");
        static_assert(DeclaresOwnerLog<OwnerT>,
            "goldenTraceScene::Scene::logOf: the owner declares no Log, so the scene keeps no per-character log for it; read a log only "
            "from an owner that declares struct Log and its note (was refused by overload resolution alone, C2672 with no message)");
        if constexpr ((std::same_as<OwnerT, Owners> || ...) && DeclaresOwnerLog<OwnerT>)
            return static_cast<const OwnerLogs<OwnerT>&>(ownerLogs).byId.at(id);
    }

    uint32_t characterIdOfRoot(BodyId rootBodyId) const
    {
        const auto found = characterIdByRootBodyId.find(rootBodyId.value);
        return found == characterIdByRootBodyId.end() ? 0u : found->second;
    }

    void record(goldenTrace::Recorder& recorder, uint32_t tick) const
    {
        static_assert(sizeof...(Owners) > 0u,
            "goldenTraceScene::Scene::record: the scene names no field owner, so a sample would record no field; "
            "name the owners as goldenTraceScene::Scene<ScenarioT, Owners...>");
        static_assert((FieldOwner<Owners, Scene> && ...),
            "goldenTraceScene::Scene::record: every owner declares template <class SceneT> static void record(const SceneT& scene, "
            "goldenTrace::Recorder& recorder, const std::string& prefix, unsigned int id); an owner that declares a per-character "
            "Log also declares template <class SceneT> static void note(const SceneT& scene, Log& log, unsigned int id, uint32_t tick)");
        recorder.beginSample(tick);
        if constexpr ((FieldOwner<Owners, Scene> && ...))
            for (const Character& character : ScenarioT::characters())
                (Owners::template record<Scene>(*this, recorder, character.prefix, character.id), ...);
        recorder.endSample();
    }

    RuntimeLease lease;
    JoltWorldAccessScope accessScope;
    simulatableBrawler::StaticData staticData;
    std::vector<SlotBodyTemplate> slotTemplate;
    StaticWorldDescription queryableStatics;
    StaticWorldDescription physicsOnlyStatics;
    JoltWorld world;
    JoltTickStaticBodies staticBodies;
    JoltPhysicsBodyAdapter bodies;
    JoltSpatialQueryAdapter query;
    Storage storage;
    SystemsExec systems;
    Executor executor;
    BodySlotOccupancy occupancy;
    brawlerRingout::SpawnSlotAllocator spawnSlots;
    std::unordered_map<uint32_t, uint32_t> characterIdByRootBodyId;
    OwnerLogSet<Owners...> ownerLogs;
};

template <Scenario ScenarioT, typename... Owners>
goldenTrace::Trace runScenario(std::optional<goldenTrace::Nudge> nudge = std::nullopt, float gravityScale = 1.f)
{
    static_assert(sizeof...(Owners) > 0u,
        "goldenTraceScene::runScenario: name at least one field owner, runScenario<ScenarioT, Owners...>; a run with no owner records no field");
    goldenTrace::Trace trace;
    goldenTrace::Recorder recorder(trace);
    Scene<ScenarioT, Owners...> scene(nudge, gravityScale);
    scene.record(recorder, 0u);
    for (uint32_t tick = 1u; tick <= ScenarioT::kScenarioTicks; ++tick)
    {
        scene.step(tick);
        if (ScenarioT::isSampleTick(tick))
            scene.record(recorder, tick);
    }
    return trace;
}

template <Scenario ScenarioT>
std::vector<goldenTrace::Nudge> envelopeNudges()
{
    std::vector<goldenTrace::Nudge> nudges;
    for (const Character& character : ScenarioT::characters())
        for (const uint32_t component : { 0u, 1u })
            for (const int direction : { +1, -1 })
                nudges.push_back(goldenTrace::Nudge{ character.id, component, direction });
    return nudges;
}

template <Scenario ScenarioT>
goldenTrace::GoldenView viewOf(const goldenTrace::Trace& trace, std::vector<goldenTrace::FieldRecord>& fields,
    goldenTrace::GoldenHeader& header)
{
    fields.clear();
    for (const goldenTrace::FieldSpec& field : trace.fields)
        fields.push_back(goldenTrace::FieldRecord{ field.name.c_str(), goldenTrace::tagLetter(field.tag), field.components });
    header = goldenTrace::GoldenHeader{ goldenTrace::kFormatVersion, goldenTrace::kSimulationAxisFrame,
        goldenTrace::kSimulationUnitsPerMetre, ScenarioT::kDtSeconds,
        ScenarioT::kScenarioTicks, "live", ScenarioT::kGenerator };
    return goldenTrace::GoldenView{ &header, fields.data(), fields.size(), trace.ticks.data(), trace.ticks.size(), trace.values.data(),
        trace.values.size() };
}

inline void printMetrics(const char* label, const std::array<double, goldenTrace::kTagCount>& metrics)
{
    std::printf("[GoldenTrace.%s]", label);
    for (std::size_t tag = 0; tag < goldenTrace::kTagCount; ++tag)
        std::printf(" %c=%.9g", goldenTrace::kTagLetters[tag], metrics[tag]);
    std::printf("\n");
}

inline void printBounds(const goldenTrace::CompareResult& result)
{
    for (std::size_t index = 0; index < goldenTrace::kBoundClassCount; ++index)
    {
        const goldenTrace::ClassMaximum& largest = result.classMaximum[index];
        const double bound = goldenTrace::kBounds[index];
        const double ratio = largest.metric == 0.0 ? 0.0 : largest.metric / bound;
        const std::string worst = largest.field.empty() ? std::string("none")
                                                        : "tick " + std::to_string(largest.tick) + " field '" + largest.field + "'";
        std::printf("[GoldenTrace.bound] class=%s max=%.9g bound=%.9g maxOverBound=%.6g worst=%s\n", goldenTrace::kBoundClassNames[index],
            largest.metric, bound, ratio, worst.c_str());
    }
}

inline void printSignedZero(const goldenTrace::CompareResult& result)
{
    std::printf("[GoldenTrace.signedZero]");
    for (std::size_t tag = 0; tag < goldenTrace::kTagCount; ++tag)
        if (static_cast<goldenTrace::Tag>(tag) != goldenTrace::Tag::Exact)
            std::printf(" %c=%zu", goldenTrace::kTagLetters[tag], result.signedZeroOnly[tag]);
    std::printf(" first=%s\n", result.firstSignedZero.empty() ? "none" : result.firstSignedZero.c_str());
}

inline bool writeBytes(const std::string& path, const std::string& bytes)
{
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(file);
}

inline std::optional<std::string> environmentValue(const char* name)
{
#if defined(_MSC_VER)
    char* value = nullptr;
    std::size_t length = 0;
    if (_dupenv_s(&value, &length, name) != 0 || value == nullptr)
        return std::nullopt;
    std::string text(value);
    std::free(value);
    return text;
#else
    const char* value = std::getenv(name);
    return value != nullptr ? std::optional<std::string>(value) : std::nullopt;
#endif
}

inline std::optional<goldenTrace::Mode> modeFromEnvironment()
{
    const std::string mode = environmentValue("OG_GOLDEN_MODE").value_or("");
    if (mode.empty() || mode == "exact")
        return goldenTrace::Mode::Exact;
    if (mode == "bounds")
        return goldenTrace::Mode::Bounds;
    return std::nullopt;
}

template <Scenario ScenarioT, typename... Owners>
void requireMatchesTheRecordedTrace(bool recorded, const goldenTrace::GoldenView& golden, const goldenTrace::EnvelopeView& envelope)
{
    static_assert(sizeof...(Owners) > 0u,
        "goldenTraceScene::requireMatchesTheRecordedTrace: name at least one field owner, requireMatchesTheRecordedTrace<ScenarioT, Owners...>");
    REQUIRE(recorded);
    const std::optional<goldenTrace::Mode> mode = modeFromEnvironment();
    {
        INFO("OG_GOLDEN_MODE is exact (the default) or bounds");
        REQUIRE(mode.has_value());
    }

    REQUIRE(golden.header->formatVersion == goldenTrace::kFormatVersion);
    REQUIRE(envelope.header->formatVersion == goldenTrace::kFormatVersion);
    REQUIRE(std::bit_cast<uint32_t>(golden.header->dtSeconds) == std::bit_cast<uint32_t>(ScenarioT::kDtSeconds));
    REQUIRE(golden.header->scenarioTicks == ScenarioT::kScenarioTicks);
    if (*mode == goldenTrace::Mode::Exact)
    {
        INFO("exact mode compares a golden recorded in the same frame and unit; run OG_GOLDEN_MODE=bounds across a flip");
        REQUIRE(golden.header->axisFrame == goldenTrace::kSimulationAxisFrame);
        REQUIRE(std::bit_cast<uint32_t>(golden.header->unitsPerMetre)
            == std::bit_cast<uint32_t>(goldenTrace::kSimulationUnitsPerMetre));
    }

    const goldenTrace::Trace live = runScenario<ScenarioT, Owners...>();
    const goldenTrace::CompareResult result = *mode == goldenTrace::Mode::Exact ? goldenTrace::compareExact(golden, live)
                                                                                : goldenTrace::compareBounds(golden, envelope, live);
    std::printf("[GoldenTrace.compare] mode=%s golden=(axisFrame %u, unitsPerMetre %g, %s) live=(axisFrame %u, unitsPerMetre %g) "
                "samples=%zu fields=%zu values=%zu mismatchingFields=%zu samplesPassedBeforeFirstMismatch=%u\n",
        *mode == goldenTrace::Mode::Exact ? "exact" : "bounds", golden.header->axisFrame, double(golden.header->unitsPerMetre),
        golden.header->sourceCommit, goldenTrace::kSimulationAxisFrame, double(goldenTrace::kSimulationUnitsPerMetre),
        result.comparedSamples,
        live.fields.size(), live.values.size(), result.mismatchingValues, result.ticksPassedBeforeFirstMismatch);
    printMetrics("maxMetric", result.maxMetric);
    if (*mode == goldenTrace::Mode::Exact)
        printSignedZero(result);
    if (*mode == goldenTrace::Mode::Bounds)
    {
        printBounds(result);
        printMetrics("envelopeRatio", result.envelopeRatio);
    }
    if (!result.firstMismatch.empty())
        std::printf("[GoldenTrace.firstMismatch] %s\n", result.firstMismatch.c_str());

    CHECK(result.schemaProblem == "");
    CHECK(result.firstMismatch == "");
    REQUIRE(result.passed());
}

template <Scenario ScenarioT, typename... Owners>
goldenTrace::Trace recordGoldenAndEnvelope(const std::string& goldenFileName, const std::string& envelopeFileName,
    std::string_view docsPointerLine = goldenTrace::kFormatDocsPointerLine)
{
    static_assert(sizeof...(Owners) > 0u,
        "goldenTraceScene::recordGoldenAndEnvelope: name at least one field owner, recordGoldenAndEnvelope<ScenarioT, Owners...>");
    const std::optional<std::string> outDirectory = environmentValue("OG_GOLDEN_OUT");
    REQUIRE(outDirectory.has_value());
    const std::string source = environmentValue("OG_GOLDEN_SOURCE").value_or("unknown");
    const std::string generator = Catch::getResultCapture().getCurrentTestName();
    REQUIRE_FALSE(generator.empty());

    const goldenTrace::Trace base = runScenario<ScenarioT, Owners...>();
    const goldenTrace::Trace repeat = runScenario<ScenarioT, Owners...>();
    std::vector<goldenTrace::FieldRecord> fields;
    goldenTrace::GoldenHeader header{};
    const goldenTrace::CompareResult rerun = goldenTrace::compareExact(viewOf<ScenarioT>(base, fields, header), repeat);
    INFO(rerun.firstMismatch);
    INFO(rerun.firstSignedZero);
    REQUIRE(rerun.passed());
    REQUIRE(rerun.firstSignedZero.empty());

    const std::vector<goldenTrace::Nudge> nudges = envelopeNudges<ScenarioT>();
    std::vector<goldenTrace::Trace> nudgedRuns;
    for (const goldenTrace::Nudge& nudge : nudges)
        nudgedRuns.push_back(runScenario<ScenarioT, Owners...>(nudge));
    const std::vector<goldenTrace::EnvelopeRow> envelope = goldenTrace::envelopeOf(base, nudgedRuns);

    const std::string golden = goldenTrace::writeGoldenInl(base, ScenarioT::kDtSeconds, ScenarioT::kScenarioTicks, source,
        generator.c_str(), docsPointerLine);
    const std::string envelopeText = goldenTrace::writeEnvelopeInl(base.ticks, envelope, nudges, source, docsPointerLine);
    const std::string directory = *outDirectory + "/";
    REQUIRE(writeBytes(directory + goldenFileName, golden));
    REQUIRE(writeBytes(directory + envelopeFileName, envelopeText));

    std::array<double, goldenTrace::kTagCount> envelopeMax{};
    for (const goldenTrace::EnvelopeRow& row : envelope)
        for (std::size_t tag = 0; tag < goldenTrace::kTagCount; ++tag)
            envelopeMax[tag] = std::max(envelopeMax[tag], row[tag]);
    std::printf("[GoldenTrace.record] samples=%zu fields=%zu values=%zu goldenBytes=%zu envelopeBytes=%zu runs=%zu source=%s\n",
        base.ticks.size(), base.fields.size(), base.values.size(), golden.size(), envelopeText.size(), nudgedRuns.size(), source.c_str());
    printMetrics("envelopeMax", envelopeMax);
    for (std::size_t sample = 0; sample < base.ticks.size(); ++sample)
    {
        if (envelope[sample][static_cast<std::size_t>(goldenTrace::Tag::Exact)] > 0.0)
        {
            std::printf("[GoldenTrace.envelopeFirstDiscreteDivergence] tick=%u differingDiscreteValues=%.0f\n", base.ticks[sample],
                envelope[sample][static_cast<std::size_t>(goldenTrace::Tag::Exact)]);
            break;
        }
    }
    return base;
}

} // namespace goldenTraceScene
