// SPDX-License-Identifier: BUSL-1.1
// docs/HitDetectionSystemsTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/Attack/BrawlerHitDetectionSystem.h"
#include "OGBrawler/Attack/BrawlerHitRoutingSystem.h"
#include "OGBrawler/Attacks/Radial/RadialHitDetectionSystem.h"
#include "OGBrawler/Attacks/Projectile/ProjectileHitDetectionSystem.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "BrawlerTestInputs.h"
#include "OGBrawler/Attack/HitReaction.h"
#include "OGBrawler/Attack/BrawlerInboundHit.h"
#include "OGBrawler/Attacks/Radial/DAttackDirectionClassifier.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGSimulation/SimulationObjectStorage.h"
#include "OGSimulation/SimulatableList.h"
#include "OGSimulation/StorageView.h"
#include "OGSimulation/SystemsExecutor.h"
#include "OGSimulation/SimulationTimeContext.h"
#include "OGSimulation/PhysicsBodyAdapter.h"
#include "OGSimulation/SpatialQueryAdapter.h"
#include "OGSimulation/PhysicsBodyState.h"
#include "OGSimulation/SpatialQueryResult.h"
#include "OGSimulation/SimulationFrame.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "glm/geometric.hpp"

namespace hitDetectionSystemsTests
{

constexpr float kDt = 1.f / 60.f;

using Brawlers   = SimulatableList<SimulatableBrawler>;
using StaticData = simulatableBrawler::StaticData;

template <typename PhysicsT, typename QueryT>
struct OldSystems
{
    using Detection = brawlerHitDetection::System<PhysicsT, QueryT>;
    using Exec = SimulationSystemsExecutor<Brawlers, StaticData, Detection, brawlerHitRouting::System>;
    static Exec build(PhysicsT& phys, QueryT& query)
    {
        return Exec(std::piecewise_construct, Detection(phys, query), brawlerHitRouting::System{});
    }
};

template <typename PhysicsT, typename QueryT>
struct NewSystems
{
    using Radial     = brawlerRadial::HitDetectionSystem<PhysicsT, QueryT>;
    using Projectile = brawlerProjectile::HitDetectionSystem<PhysicsT, QueryT>;
    using Exec = SimulationSystemsExecutor<Brawlers, StaticData, Radial, Projectile, brawlerHitRouting::System>;
    static Exec build(PhysicsT& phys, QueryT& query)
    {
        return Exec(systemsFromServices, phys, query);
    }
};

inline std::string bits(float f)
{
    char text[12];
    std::snprintf(text, sizeof(text), "%08x", static_cast<unsigned int>(std::bit_cast<std::uint32_t>(f)));
    return text;
}
inline std::string bits(const glm::vec2& v) { return bits(v.x) + "," + bits(v.y); }
inline std::string bits(const glm::vec3& v) { return bits(v.x) + "," + bits(v.y) + "," + bits(v.z); }

inline std::string hitText(const dAttackRadialSimulation::DAttackHit& hit)
{
    return "[t" + std::to_string(static_cast<unsigned int>(hit.targetId))
         + " r" + std::to_string(hit.hitRootBodyId.value)
         + " p" + bits(hit.position) + " s" + bits(hit.swingTangent) + "]";
}

inline std::string detectionOf(unsigned int id, const SimulatableBrawler& brawler)
{
    const auto& derived    = brawler.getAllState().getDerivedState();
    const auto& radial     = derived.get<dAttackRadialSimulation::DerivedState>();
    const auto& projectile = derived.get<brawlerProjectileSimulation::DerivedState>();
    const auto& inbound    = derived.get<brawlerInboundHit::DerivedState>();
    std::string text = " b" + std::to_string(id) + "{hits:";
    for (const dAttackRadialSimulation::DAttackHit& hit : radial.getHitsThisTick())
        text += hitText(hit);
    text += " blocked:" + std::string(radial.getGuardBlockedThisTick() ? "1" : "0") + " guardHits:";
    for (const dAttackRadialSimulation::DAttackHit& hit : radial.getGuardHits())
        text += hitText(hit);
    text += " shots:";
    for (const auto& shot : projectile.detectedThisTick)
        text += "[o" + std::to_string(static_cast<unsigned int>(shot.outcome))
              + " r" + std::to_string(shot.struckRootBodyId.value)
              + " p" + bits(shot.objectPosition) + " g" + bits(shot.targetRootPosition)
              + " u" + bits(shot.guardUp) + "]";
    text += " inbound:hit" + std::string(inbound.wasHitThisTick ? "1" : "0")
          + " blocked" + std::string(inbound.wasGuardBlockedThisTick ? "1" : "0")
          + " kind" + std::to_string(static_cast<unsigned int>(inbound.reactionKind))
          + " speed" + bits(inbound.knockbackSpeed) + " flinch" + bits(inbound.flinchDuration)
          + " xy" + bits(inbound.hitDirectionXY) + " world" + bits(inbound.hitDirectionWorld) + "}";
    return text;
}

inline const char* stateName(DAttackState s) { return dAttackMachineSimulation::dAttackStateName(s); }

struct Trace
{
    std::string log;
    std::string outcome;
};

inline std::string firstDifference(const std::string& a, const std::string& b)
{
    std::size_t lineStart = 0;
    for (std::size_t i = 0; i < (std::min)(a.size(), b.size()); ++i)
    {
        if (a[i] != b[i])
            return "old: " + a.substr(lineStart, a.find('\n', lineStart) - lineStart)
                 + "\nnew: " + b.substr(lineStart, b.find('\n', lineStart) - lineStart);
        if (a[i] == '\n')
            lineStart = i + 1;
    }
    return a.size() == b.size() ? std::string("none") : "lengths differ: old " + std::to_string(a.size())
                                                       + ", new " + std::to_string(b.size());
}

inline void checkSame(const Trace& oldRun, const Trace& newRun, const std::string& mustSee)
{
    INFO("first difference in the log: " << firstDifference(oldRun.log, newRun.log));
    INFO("outcome (old): " << oldRun.outcome);
    INFO("outcome (new): " << newRun.outcome);
    REQUIRE(oldRun.log.find(mustSee) != std::string::npos);
    CHECK(newRun.log == oldRun.log);
    CHECK(newRun.outcome == oldRun.outcome);
}

namespace melee
{
constexpr std::uint32_t kAttackerRoot     = 20u;
constexpr std::uint32_t kTargetRoot       = 21u;
constexpr std::uint32_t kTargetGuardBody  = 22u;
constexpr std::uint32_t kTargetGuardShape = 23u;
constexpr std::uint32_t kRadialVolume     = 7u;
constexpr float kTargetDistance = 1.5f;
constexpr int kContactSwingTick = 24;

inline glm::vec3 blockingAim()   { return glm::vec3(-std::sin(0.5f), 0.f, std::cos(0.5f)); }
inline glm::vec3 turnedAwayAim() { return glm::vec3(0.f, 0.f, -1.f); }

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
    mutable std::string calls;

    SpatialQueryReport overlap(const std::vector<QueryVolumeId>& volumeIds) const
    {
        calls += " overlap(";
        for (const QueryVolumeId& v : volumeIds)
            calls += std::to_string(v.value) + ";";
        calls += ")";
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

    SweepHit sweep(QueryVolumeId v, const glm::mat4&, const glm::vec3&) const
    {
        calls += " sweep(" + std::to_string(v.value) + ")";
        return SweepHit{};
    }
    void setVolumeParentTransform(QueryVolumeId v, const glm::mat4& m)
    {
        calls += " parent(" + std::to_string(v.value) + ":" + bits(glm::vec3(m[3])) + ")";
    }
    void enableShape(ShapeId id)  { if (id == ShapeId{ kTargetGuardShape }) guardShapeEnabled = true; }
    void disableShape(ShapeId id) { if (id == ShapeId{ kTargetGuardShape }) guardShapeEnabled = false; }
};
static_assert(SpatialQueryAdapter<Query>);

enum class Order { TargetFirst, AttackerFirst };

struct Sample
{
    DAttackState    attackerMachine = DAttackState::Idle;
    DAttackState    targetMachine   = DAttackState::Idle;
    HitReactionKind targetReaction  = HitReactionKind::Stun;
    bool            targetWasHit    = false;
    std::size_t     ledgerTargets   = 0;
    std::size_t     guardHits       = 0;

    std::string text() const
    {
        return std::string(stateName(attackerMachine)) + "/" + stateName(targetMachine)
             + " reaction" + std::to_string(static_cast<unsigned int>(targetReaction))
             + " hit" + (targetWasHit ? "1" : "0") + " ledger" + std::to_string(ledgerTargets)
             + " guardHits" + std::to_string(guardHits) + "; ";
    }
};

struct Scenario
{
    bool      stunTargetOnTickZero = true;
    glm::vec3 targetAimBeforeContact = blockingAim();
    glm::vec3 targetAimFromContact   = blockingAim();
    bool      attackerSwings = true;
    int       extraTicksAfterContact = 3;
};

template <template <typename, typename> class SystemsT>
struct Rig
{
    using Systems = SystemsT<Physics, Query>;
    using Exec    = typename Systems::Exec;

    StaticData staticData;
    SimulationObjectStorage<SimulatableBrawler> storage;
    Physics phys;
    Query   query;
    Exec    exec = Systems::build(phys, query);
    std::string log;

    Rig()
    {
        staticData.m_movementStaticData.drivesBody = false;
        storage.add<SimulatableBrawler>(0u, SimulatableBrawler(staticData));
        storage.add<SimulatableBrawler>(1u, SimulatableBrawler(staticData));
        brawler(0u).setCharacterBindings({ BodyId{ kAttackerRoot } });
        brawler(1u).setCharacterBindings({ BodyId{ kTargetRoot } });

        brawler(0u).editPhysicsComposite()
            .edit<dAttackRadialSimulation::PhysicsDeclaration>()
            .bindings.queryVolumeIds = { QueryVolumeId{ kRadialVolume } };

        auto& guard = brawler(1u).editPhysicsComposite()
            .edit<dAttackGuardSimulation::PhysicsDeclaration>().bindings;
        guard.ownBodyId    = BodyId{ kTargetGuardBody };
        guard.parentBodyId = BodyId{ kTargetRoot };
        guard.shapeIds     = { ShapeId{ kTargetGuardShape } };

        exec.notifyCharacterRegistered(0u, storage, staticData, /*isAuthority*/ true);
        exec.notifyCharacterRegistered(1u, storage, staticData, /*isAuthority*/ true);
        firePreIntegrate(0u);
    }

    SimulatableBrawler& brawler(unsigned int id) { return storage.get<SimulatableBrawler>(id); }

    static simulatableBrawler::PlayerInput makeInput(const glm::vec3& aim, bool attackLeft,
                                                     const glm::vec2& stick, std::uint8_t flags)
    {
        const glm::vec3 moveWorld = simFrame::fromForwardRight(stick, 0.f);
        return brawlerTestInputs::make({ .aimDirection       = aim,
                                         .attackLeft         = attackLeft,
                                         .moveStick          = stick,
                                         .moveDirectionWorld = moveWorld,
                                         .flags              = flags });
    }

    void record(const char* phase, std::uint32_t t)
    {
        log += std::string(phase) + std::to_string(t) + query.calls + " |"
             + detectionOf(0u, brawler(0u)) + detectionOf(1u, brawler(1u)) + "\n";
        query.calls.clear();
    }

    void integrateBoth(std::uint32_t t, Order order,
                       const simulatableBrawler::PlayerInput& attackerInput,
                       const simulatableBrawler::PlayerInput& targetInput)
    {
        const SimulationTimeStep step(t, false, false, false, kDt);
        if (order == Order::TargetFirst)
        {
            brawler(1u).integrate(step, targetInput, phys, query, staticData);
            brawler(0u).integrate(step, attackerInput, phys, query, staticData);
        }
        else
        {
            brawler(0u).integrate(step, attackerInput, phys, query, staticData);
            brawler(1u).integrate(step, targetInput, phys, query, staticData);
        }
        record("integrate", t);
    }

    void firePostIntegrate(std::uint32_t t, bool resim = false)
    {
        exec.firePostIntegrate(SimulationTimeStep(t, resim, false, false, kDt),
                               storage, staticData, /*isAuthority*/ !resim);
        record("post", t);
    }

    void firePreIntegrate(std::uint32_t t, bool resim = false)
    {
        exec.firePreIntegrate(SimulationTimeStep(t, resim, false, false, kDt),
                              storage, staticData, /*isAuthority*/ !resim);
        record("pre", t);
    }

    void tick(std::uint32_t t, Order order,
              const simulatableBrawler::PlayerInput& attackerInput,
              const simulatableBrawler::PlayerInput& targetInput)
    {
        integrateBoth(t, order, attackerInput, targetInput);
        firePostIntegrate(t);
        firePreIntegrate(t + 1u);
    }

    Sample sample()
    {
        Sample s{};
        const auto& attacker = brawler(0u).getAllState();
        const auto& target   = brawler(1u).getAllState();
        s.attackerMachine = attacker.getState().get<dAttackMachineSimulation::State>().m_currentState;
        s.targetMachine   = target.getState().get<dAttackMachineSimulation::State>().m_currentState;
        s.targetReaction  = target.getState().get<dAttackMachineSimulation::State>().m_hitReaction;
        s.targetWasHit    = target.getDerivedState().get<brawlerInboundHit::DerivedState>().wasHitThisTick;
        const auto& radial = attacker.getDerivedState().get<dAttackRadialSimulation::DerivedState>();
        const auto& ledger = attacker.getState().get<dAttackRadialSimulation::State>().hitTargets;
        s.ledgerTargets = static_cast<std::size_t>(std::count_if(ledger.begin(), ledger.end(),
            [](SimCharacterId id) { return id != SimCharacterId::None; }));
        s.guardHits = radial.getGuardHits().size();
        return s;
    }
};

template <template <typename, typename> class SystemsT>
void seedStun(Rig<SystemsT>& rig)
{
    const HitReactionSpec& stun = rig.staticData.m_hitReactions[dAttackDirection::kForwardSequenceId].reaction;
    auto& slice = rig.brawler(1u).editAllState().editDerivedState()
        .template edit<brawlerInboundHit::DerivedState>();
    slice.wasHitThisTick = true;
    slice.reactionKind   = stun.kind;
    slice.flinchDuration = stun.lockoutDuration;
}

template <template <typename, typename> class SystemsT>
Trace measureFirstIdleTick(int& firstIdle)
{
    Rig<SystemsT> rig;
    seedStun(rig);
    const auto idleAttacker = Rig<SystemsT>::makeInput(glm::vec3(0.f, 0.f, -1.f), false, glm::vec2(0.f), 0u);
    const auto target = Rig<SystemsT>::makeInput(blockingAim(), false, glm::vec2(0.f),
                                                 brawlerMovementSimulation::kInputFlagHoldGuard);
    firstIdle = -1;
    for (int t = 0; t < 200 && firstIdle < 0; ++t)
    {
        rig.tick(static_cast<std::uint32_t>(t), Order::TargetFirst, idleAttacker, target);
        if (t > 0 && rig.sample().targetMachine == DAttackState::Idle)
            firstIdle = t;
    }
    return { rig.log, "firstIdle=" + std::to_string(firstIdle) };
}

template <template <typename, typename> class SystemsT>
Trace runArm(Order order, const Scenario& scenario, int contactTick)
{
    Rig<SystemsT> rig;
    if (scenario.stunTargetOnTickZero)
        seedStun(rig);

    std::string outcome;
    const int pressTick = contactTick - kContactSwingTick;
    const glm::vec3 attackerAim = glm::vec3(0.f, 0.f, -1.f);
    for (int t = 0; t <= contactTick + scenario.extraTicksAfterContact; ++t)
    {
        const bool press = scenario.attackerSwings && t == pressTick;
        const auto attacker = Rig<SystemsT>::makeInput(attackerAim, press,
            press ? glm::vec2(0.f, -1.f) : glm::vec2(0.f), 0u);
        const auto target = Rig<SystemsT>::makeInput(
            t < contactTick ? scenario.targetAimBeforeContact : scenario.targetAimFromContact,
            false, glm::vec2(0.f), brawlerMovementSimulation::kInputFlagHoldGuard);

        rig.query.weaponOverlapsTarget = t >= contactTick;
        rig.tick(static_cast<std::uint32_t>(t), order, attacker, target);
        outcome += rig.sample().text();
    }
    return { rig.log, outcome };
}

template <template <typename, typename> class SystemsT>
Trace stunExitBothOrders()
{
    int firstIdle = -1;
    Trace trace = measureFirstIdleTick<SystemsT>(firstIdle);
    REQUIRE(firstIdle > kContactSwingTick);
    for (const Order order : { Order::TargetFirst, Order::AttackerFirst })
    {
        const Trace arm = runArm<SystemsT>(order, Scenario{}, firstIdle);
        trace.log += "--- arm\n" + arm.log;
        trace.outcome += " | " + arm.outcome;
    }
    return trace;
}

template <template <typename, typename> class SystemsT>
Trace guardTurnedOnTheContactTick()
{
    Scenario scenario{};
    scenario.stunTargetOnTickZero   = false;
    scenario.targetAimBeforeContact = turnedAwayAim();
    scenario.targetAimFromContact   = blockingAim();
    Trace trace;
    for (const Order order : { Order::TargetFirst, Order::AttackerFirst })
    {
        const Trace arm = runArm<SystemsT>(order, scenario, 40);
        trace.log += "--- arm\n" + arm.log;
        trace.outcome += " | " + arm.outcome;
    }
    return trace;
}

template <template <typename, typename> class SystemsT>
Trace guardBlockLiveAndReplay()
{
    const int T = 40;
    Rig<SystemsT> rig;
    const glm::vec3 attackerAim = glm::vec3(0.f, 0.f, -1.f);
    auto attackerInput = [&](int t)
    {
        const bool press = t == T - kContactSwingTick;
        return Rig<SystemsT>::makeInput(attackerAim, press,
            press ? glm::vec2(0.f, -1.f) : glm::vec2(0.f), 0u);
    };
    const auto targetInput = Rig<SystemsT>::makeInput(blockingAim(), false, glm::vec2(0.f),
        brawlerMovementSimulation::kInputFlagHoldGuard);

    std::string outcome;
    simulatableBrawler::State savedAttacker;
    simulatableBrawler::State savedTarget;
    for (int t = 0; t <= T + 1; ++t)
    {
        rig.query.weaponOverlapsTarget = t >= T;
        rig.tick(static_cast<std::uint32_t>(t), Order::TargetFirst, attackerInput(t), targetInput);
        outcome += rig.sample().text();
        if (t == T - 1)
        {
            savedAttacker = rig.brawler(0u).getAllState().getState();
            savedTarget   = rig.brawler(1u).getAllState().getState();
        }
    }

    rig.brawler(0u).editAllState().editState() = savedAttacker;
    rig.brawler(1u).editAllState().editState() = savedTarget;
    rig.query.weaponOverlapsTarget = false;
    rig.firePreIntegrate(static_cast<std::uint32_t>(T), /*resim*/ true);
    outcome += " replay: ";
    for (int t = T; t <= T + 1; ++t)
    {
        rig.query.weaponOverlapsTarget = true;
        const SimulationTimeStep step(static_cast<std::uint32_t>(t), true, false, false, kDt);
        rig.brawler(1u).integrate(step, targetInput, rig.phys, rig.query, rig.staticData);
        rig.brawler(0u).integrate(step, attackerInput(t), rig.phys, rig.query, rig.staticData);
        rig.record("integrate", static_cast<std::uint32_t>(t));
        rig.firePostIntegrate(static_cast<std::uint32_t>(t), /*resim*/ true);
        rig.firePreIntegrate(static_cast<std::uint32_t>(t + 1), /*resim*/ true);
        outcome += rig.sample().text();
    }
    return { rig.log, outcome };
}

template <template <typename, typename> class SystemsT>
Trace detectionRunsOnlyInThePreIntegratePass()
{
    Rig<SystemsT> rig;
    const glm::vec3 attackerAim = glm::vec3(0.f, 0.f, -1.f);
    const auto idleTarget = Rig<SystemsT>::makeInput(turnedAwayAim(), false, glm::vec2(0.f), 0u);
    const auto press   = Rig<SystemsT>::makeInput(attackerAim, true,  glm::vec2(0.f, -1.f), 0u);
    const auto release = Rig<SystemsT>::makeInput(attackerAim, false, glm::vec2(0.f), 0u);

    rig.tick(0u, Order::AttackerFirst, press, idleTarget);
    rig.query.weaponOverlapsTarget = true;
    const int beforeIntegrate = rig.query.radialOverlapCalls;
    rig.integrateBoth(1u, Order::AttackerFirst, release, idleTarget);
    const int afterIntegrate = rig.query.radialOverlapCalls;
    rig.firePostIntegrate(1u);
    const int afterPost = rig.query.radialOverlapCalls;
    rig.firePreIntegrate(2u);
    const int afterPre = rig.query.radialOverlapCalls;
    return { rig.log, "integrate " + std::to_string(afterIntegrate - beforeIntegrate)
                    + " post " + std::to_string(afterPost - afterIntegrate)
                    + " pre " + std::to_string(afterPre - afterPost) + " " + rig.sample().text() };
}

template <template <typename, typename> class SystemsT>
void recordPresent(Rig<SystemsT>& rig, const char* phase, std::uint32_t t)
{
    std::map<unsigned int, const SimulatableBrawler*> present;
    rig.storage.template forEachSimulatable<SimulatableBrawler>(
        [&present](unsigned int id, SimulatableBrawler& brawler) { present[id] = &brawler; });
    rig.log += std::string(phase) + std::to_string(t) + rig.query.calls + " |";
    for (const auto& [id, brawler] : present)
        rig.log += detectionOf(id, *brawler);
    rig.log += "\n";
    rig.query.calls.clear();
}

template <template <typename, typename> class SystemsT>
std::string attackerOutcome(Rig<SystemsT>& rig)
{
    const auto& attacker = rig.brawler(0u).getAllState();
    std::string text = "ledger:";
    for (const SimCharacterId id : attacker.getState().template get<dAttackRadialSimulation::State>().hitTargets)
        text += " " + std::to_string(static_cast<unsigned int>(id));
    return text + " hits " + std::to_string(attacker.getDerivedState()
        .template get<dAttackRadialSimulation::DerivedState>().getHitsThisTick().size()) + "; ";
}

template <template <typename, typename> class SystemsT>
Trace targetUnregisteredMidSwing()
{
    Rig<SystemsT> rig;
    const glm::vec3 attackerAim = glm::vec3(0.f, 0.f, -1.f);
    const auto idleTarget = Rig<SystemsT>::makeInput(turnedAwayAim(), false, glm::vec2(0.f), 0u);
    const auto press   = Rig<SystemsT>::makeInput(attackerAim, true,  glm::vec2(0.f, -1.f), 0u);
    const auto release = Rig<SystemsT>::makeInput(attackerAim, false, glm::vec2(0.f), 0u);

    rig.tick(0u, Order::AttackerFirst, press, idleTarget);
    std::string outcome = attackerOutcome(rig);

    rig.exec.notifyCharacterUnregistered(1u, rig.storage, rig.staticData, /*isAuthority*/ true);
    rig.storage.template remove<SimulatableBrawler>(1u);
    rig.log += "unregistered 1\n";
    rig.query.weaponOverlapsTarget = true;

    const auto passAfter = [&rig](std::uint32_t t, bool withNewcomer,
                                  const simulatableBrawler::PlayerInput& attackerInput,
                                  const simulatableBrawler::PlayerInput& newcomerInput)
    {
        const SimulationTimeStep step(t, false, false, false, kDt);
        rig.brawler(0u).integrate(step, attackerInput, rig.phys, rig.query, rig.staticData);
        if (withNewcomer)
            rig.brawler(2u).integrate(step, newcomerInput, rig.phys, rig.query, rig.staticData);
        recordPresent(rig, "integrate", t);
        rig.exec.firePostIntegrate(step, rig.storage, rig.staticData, /*isAuthority*/ true);
        recordPresent(rig, "post", t);
        const int before = rig.query.radialOverlapCalls;
        rig.exec.firePreIntegrate(SimulationTimeStep(t + 1u, false, false, false, kDt),
                                  rig.storage, rig.staticData, /*isAuthority*/ true);
        recordPresent(rig, "pre", t + 1u);
        rig.log += "pre " + std::to_string(t + 1u) + " radial overlaps: "
                 + std::to_string(rig.query.radialOverlapCalls - before) + ", attacker hits: "
                 + std::to_string(rig.brawler(0u).getAllState().getDerivedState()
                       .template get<dAttackRadialSimulation::DerivedState>().getHitsThisTick().size()) + "\n";
    };

    passAfter(1u, false, release, idleTarget);
    outcome += attackerOutcome(rig);

    rig.storage.template add<SimulatableBrawler>(2u, SimulatableBrawler(rig.staticData));
    rig.brawler(2u).setCharacterBindings({ BodyId{ kTargetRoot } });
    rig.exec.notifyCharacterRegistered(2u, rig.storage, rig.staticData, /*isAuthority*/ true);
    rig.log += "registered 2\n";

    passAfter(2u, true, release, idleTarget);
    outcome += attackerOutcome(rig);
    return { rig.log, outcome };
}
} // namespace melee

namespace projectile
{
constexpr std::uint32_t kShooterRoot      = 20u;
constexpr std::uint32_t kTargetRoot       = 21u;
constexpr std::uint32_t kTargetGuardBody  = 22u;
constexpr std::uint32_t kTargetGuardShape = 23u;
constexpr std::uint32_t kSlots            =
    static_cast<std::uint32_t>(brawlerProjectileSimulation::kMaxProjectilePoolSize);
constexpr std::uint32_t kVolume = 60u;
constexpr std::uint32_t kBody   = 70u;

inline BodyId        projectileBody(unsigned int brawler, std::uint32_t slot)   { return BodyId{ kBody + kSlots * brawler + slot }; }
inline QueryVolumeId projectileVolume(unsigned int brawler, std::uint32_t slot) { return QueryVolumeId{ kVolume + kSlots * brawler + slot }; }
inline BodyId        rootOf(unsigned int brawler) { return BodyId{ brawler == 0u ? kShooterRoot : kTargetRoot }; }

inline glm::vec3 blockingAim()   { return glm::vec3(-std::sin(0.5f), 0.f, std::cos(0.5f)); }
inline glm::vec3 shotDirection() { return -blockingAim(); }
inline glm::vec3 turnedAwayAim() { return glm::vec3(0.f, 0.f, -1.f); }

inline bool isParked(const glm::mat4& m) { return simFrame::height(glm::vec3(m[3])) < -10.f; }

struct Physics
{
    std::map<std::uint32_t, glm::mat4> transforms;

    glm::mat4 getBodyTransform(BodyId id) const
    {
        const auto it = transforms.find(id.value);
        return it == transforms.end() ? glm::mat4(1.f) : it->second;
    }
    void setBodyTransform(BodyId id, const glm::mat4& m)  { transforms[id.value] = m; }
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
    const Physics* physics = nullptr;
    bool  targetContact     = false;
    bool  guardShapeEnabled = false;
    float projectileContact = 0.f;
    std::map<std::uint32_t, glm::mat4> volumeParents;
    std::vector<std::pair<std::uint32_t, glm::mat4>> parentWrites;
    mutable int projectileOverlapCalls = 0;
    mutable std::string calls;

    SpatialQueryReport overlap(const std::vector<QueryVolumeId>& volumeIds) const
    {
        calls += " overlap(";
        for (const QueryVolumeId& v : volumeIds)
            calls += std::to_string(v.value) + ";";
        calls += ")";
        SpatialQueryReport report;
        if (volumeIds.size() != 1u)
            return report;
        const std::uint32_t volume = volumeIds[0].value;
        if (volume < kVolume || volume >= kVolume + 2u * kSlots)
            return report;
        ++projectileOverlapCalls;
        const std::uint32_t ownBody = kBody + (volume - kVolume);
        const auto parent = volumeParents.find(volume);
        const glm::vec3 at = parent == volumeParents.end() ? glm::vec3(0.f) : glm::vec3(parent->second[3]);

        if (targetContact && volume < kVolume + kSlots)
        {
            SpatialQueryHit body{};
            body.objectPosition   = glm::vec3(0.f, 0.5f, -0.f);
            body.bodyId           = BodyId{ kTargetRoot };
            body.rootBodyId       = BodyId{ kTargetRoot };
            body.objectCategories = CollisionCategories::single(collisionCategory::body);
            if (guardShapeEnabled)
            {
                SpatialQueryHit guard = body;
                guard.bodyId           = BodyId{ kTargetGuardBody };
                guard.objectCategories = CollisionCategories::single(collisionCategory::guard);
                report.hits.push_back(guard);
            }
            report.hits.push_back(body);
        }

        for (std::uint32_t b = kBody; b < kBody + 2u * kSlots; ++b)
        {
            if (b == ownBody)
                continue;
            const glm::mat4 m = physics->getBodyTransform(BodyId{ b });
            if (isParked(m))
                continue;
            const glm::vec3 p(m[3]);
            if (glm::length(p - at) > projectileContact)
                continue;
            SpatialQueryHit hit{};
            hit.objectPosition   = p;
            hit.bodyId           = BodyId{ b };
            hit.rootBodyId       = rootOf((b - kBody) / kSlots);
            hit.objectCategories = CollisionCategories::single(collisionCategory::projectile);
            report.hits.push_back(hit);
        }
        return report;
    }
    SweepHit sweep(QueryVolumeId v, const glm::mat4&, const glm::vec3&) const
    {
        calls += " sweep(" + std::to_string(v.value) + ")";
        return SweepHit{};
    }
    void setVolumeParentTransform(QueryVolumeId id, const glm::mat4& m)
    {
        volumeParents[id.value] = m;
        parentWrites.emplace_back(id.value, m);
        calls += " parent(" + std::to_string(id.value) + ":" + bits(glm::vec3(m[3])) + ")";
    }
    void enableShape(ShapeId id)  { if (id == ShapeId{ kTargetGuardShape }) guardShapeEnabled = true; }
    void disableShape(ShapeId id) { if (id == ShapeId{ kTargetGuardShape }) guardShapeEnabled = false; }
};
static_assert(SpatialQueryAdapter<Query>);

enum class Order { TargetFirst, ShooterFirst };

struct Sample
{
    DAttackState  shooterMachine = DAttackState::Idle;
    DAttackState  targetMachine  = DAttackState::Idle;
    std::uint32_t endTick[2]     = { 0u, 0u };
    unsigned int  endReason[2]   = { 0u, 0u };
    bool          targetHitAfterPre  = false;
    bool          shooterHitAfterPre = false;

    std::string text() const
    {
        return std::string(stateName(shooterMachine)) + "/" + stateName(targetMachine)
             + " end" + std::to_string(endTick[0]) + "/" + std::to_string(endReason[0])
             + "," + std::to_string(endTick[1]) + "/" + std::to_string(endReason[1])
             + " routed" + (targetHitAfterPre ? "1" : "0") + (shooterHitAfterPre ? "1" : "0") + "; ";
    }
};

template <template <typename, typename> class SystemsT>
struct Rig
{
    using Systems = SystemsT<Physics, Query>;
    using Exec    = typename Systems::Exec;

    StaticData staticData;
    SimulationObjectStorage<SimulatableBrawler> storage;
    Physics phys;
    Query   query;
    Exec    exec = Systems::build(phys, query);
    std::string log;

    Order order = Order::TargetFirst;
    bool  stunTargetOnTickZero = false;
    glm::vec3 targetAim = blockingAim();
    bool  targetHoldsGuard = true;
    std::vector<Sample> samples;

    Rig()
    {
        staticData.m_movementStaticData.drivesBody = false;
        query.physics = &phys;
        query.projectileContact = staticData.m_projectileStaticData.colliderRadius + 0.3f;

        storage.add<SimulatableBrawler>(0u, SimulatableBrawler(staticData));
        storage.add<SimulatableBrawler>(1u, SimulatableBrawler(staticData));
        brawler(0u).setCharacterBindings({ BodyId{ kShooterRoot } });
        brawler(1u).setCharacterBindings({ BodyId{ kTargetRoot } });

        auto& guard = brawler(1u).editPhysicsComposite()
            .edit<dAttackGuardSimulation::PhysicsDeclaration>().bindings;
        guard.ownBodyId    = BodyId{ kTargetGuardBody };
        guard.parentBodyId = BodyId{ kTargetRoot };
        guard.shapeIds     = { ShapeId{ kTargetGuardShape } };

        for (unsigned int b = 0u; b < 2u; ++b)
        {
            bindSlot(brawler(b).editPhysicsComposite()
                .edit<brawlerProjectileSimulation::PhysicsDeclaration<0>>(), b, 0u);
            bindSlot(brawler(b).editPhysicsComposite()
                .edit<brawlerProjectileSimulation::PhysicsDeclaration<1>>(), b, 1u);
            bindSlot(brawler(b).editPhysicsComposite()
                .edit<brawlerProjectileSimulation::PhysicsDeclaration<2>>(), b, 2u);
            for (std::uint32_t k = 0u; k < kSlots; ++k)
                park(projectileBody(b, k));
        }

        exec.notifyCharacterRegistered(0u, storage, staticData, true);
        exec.notifyCharacterRegistered(1u, storage, staticData, true);
    }

    template <typename Decl>
    static void bindSlot(Decl& declaration, unsigned int b, std::uint32_t slot)
    {
        declaration.bindings.ownBodyId      = projectileBody(b, slot);
        declaration.bindings.parentBodyId   = rootOf(b);
        declaration.bindings.queryVolumeIds = { projectileVolume(b, slot) };
    }

    void park(BodyId body)
    {
        glm::mat4 m(1.f);
        m[3] = glm::vec4(simFrame::withHeight(glm::vec3(0.f), brawlerProjectileSimulation::kParkHeight), 1.f);
        phys.setBodyTransform(body, m);
    }

    SimulatableBrawler& brawler(unsigned int id) { return storage.get<SimulatableBrawler>(id); }

    void launch(unsigned int b, std::uint32_t spawnTick, glm::vec3 spawnPos, glm::vec3 spawnDir)
    {
        auto& slot = brawler(b).editAllState().editState()
            .template edit<brawlerProjectileSimulation::State>().slots[0];
        slot.spawnTick = spawnTick;
        slot.spawnPos  = spawnPos;
        slot.spawnDir  = spawnDir;
        slot.endTick   = 0u;
        slot.endReason = 0u;
        glm::mat4 m(1.f);
        m[3] = glm::vec4(spawnPos, 1.f);
        phys.setBodyTransform(projectileBody(b, 0u), m);
    }

    static simulatableBrawler::PlayerInput makeInput(const glm::vec3& aim, std::uint8_t flags)
    {
        return brawlerTestInputs::make({ .aimDirection = aim, .flags = flags });
    }

    void seedStun()
    {
        const HitReactionSpec& stun = staticData.m_hitReactions[dAttackDirection::kForwardSequenceId].reaction;
        auto& slice = brawler(1u).editAllState().editDerivedState()
            .template edit<brawlerInboundHit::DerivedState>();
        slice.wasHitThisTick = true;
        slice.reactionKind   = stun.kind;
        slice.flinchDuration = stun.lockoutDuration;
    }

    const brawlerInboundHit::DerivedState& inbound(unsigned int id)
    {
        return brawler(id).getAllState().getDerivedState().template get<brawlerInboundHit::DerivedState>();
    }

    void record(const char* phase, std::uint32_t t)
    {
        log += std::string(phase) + std::to_string(t) + query.calls + " |"
             + detectionOf(0u, brawler(0u)) + detectionOf(1u, brawler(1u)) + "\n";
        query.calls.clear();
    }

    void step(std::uint32_t t, bool integrateShooter = true, bool integrateTarget = true,
              StepKind kind = StepKind::Normal, bool resim = false)
    {
        const SimulationTimeStep s(t, resim, kind, kDt);
        exec.firePreIntegrate(s, storage, staticData, /*isAuthority*/ !resim);
        record("pre", t);
        Sample sample{};
        sample.targetHitAfterPre  = inbound(1u).wasHitThisTick;
        sample.shooterHitAfterPre = inbound(0u).wasHitThisTick;
        if (t == 0u && stunTargetOnTickZero)
            seedStun();

        const auto shooterInput = makeInput(glm::vec3(0.f, 0.f, -1.f), 0u);
        const auto targetInput  = makeInput(targetAim,
            targetHoldsGuard ? brawlerMovementSimulation::kInputFlagHoldGuard : std::uint8_t(0u));
        auto integrateShooterNow = [&]()
        { if (integrateShooter) brawler(0u).integrate(s, shooterInput, phys, query, staticData); };
        auto integrateTargetNow = [&]()
        { if (integrateTarget) brawler(1u).integrate(s, targetInput, phys, query, staticData); };
        if (order == Order::TargetFirst) { integrateTargetNow(); integrateShooterNow(); }
        else                             { integrateShooterNow(); integrateTargetNow(); }
        record("integrate", t);

        exec.firePostIntegrate(s, storage, staticData, /*isAuthority*/ !resim);
        record("post", t);

        const auto& shooterState = brawler(0u).getAllState().getState();
        const auto& targetState  = brawler(1u).getAllState().getState();
        sample.shooterMachine = shooterState.template get<dAttackMachineSimulation::State>().m_currentState;
        sample.targetMachine  = targetState.template get<dAttackMachineSimulation::State>().m_currentState;
        const auto& a = shooterState.template get<brawlerProjectileSimulation::State>().slots[0];
        const auto& b = targetState.template get<brawlerProjectileSimulation::State>().slots[0];
        sample.endTick[0] = a.endTick;  sample.endReason[0] = a.endReason;
        sample.endTick[1] = b.endTick;  sample.endReason[1] = b.endReason;
        if (samples.size() <= t)
            samples.resize(t + 1u);
        samples[t] = sample;
    }

    std::string outcome() const
    {
        std::string text;
        for (const Sample& s : samples)
            text += s.text();
        return text;
    }
};

template <template <typename, typename> class SystemsT>
Trace measureFirstIdleTick(std::uint32_t& firstIdle)
{
    Rig<SystemsT> rig;
    rig.stunTargetOnTickZero = true;
    firstIdle = 0u;
    for (std::uint32_t t = 0u; t < 200u && firstIdle == 0u; ++t)
    {
        rig.step(t);
        if (t > 0u && rig.samples.at(t).targetMachine == DAttackState::Idle)
            firstIdle = t;
    }
    return { rig.log, "firstIdle=" + std::to_string(firstIdle) };
}

template <template <typename, typename> class SystemsT>
Trace runOrderSwapArm(Order order, std::uint32_t C)
{
    Rig<SystemsT> rig;
    rig.order = order;
    rig.stunTargetOnTickZero = true;
    const std::uint32_t spawn = C - 5u;
    for (std::uint32_t t = 0u; t <= C + 3u; ++t)
    {
        rig.query.targetContact = t >= C;
        rig.step(t);
        if (t == spawn)
            rig.launch(0u, spawn, glm::vec3(0.f, 0.5f, 4.f), shotDirection());
    }
    return { rig.log, rig.outcome() };
}

template <template <typename, typename> class SystemsT>
Trace stunExitArms(std::uint32_t offsetFromFirstIdle)
{
    std::uint32_t firstIdle = 0u;
    Trace trace = measureFirstIdleTick<SystemsT>(firstIdle);
    REQUIRE(firstIdle > 6u);
    for (const Order order : { Order::TargetFirst, Order::ShooterFirst })
    {
        const Trace arm = runOrderSwapArm<SystemsT>(order, firstIdle + offsetFromFirstIdle);
        trace.log += "--- arm\n" + arm.log;
        trace.outcome += " | " + arm.outcome;
    }
    return trace;
}

template <template <typename, typename> class SystemsT>
Trace cancelBothOrders()
{
    Trace trace;
    for (const bool alsoTarget : { false, true })
    {
        for (const Order order : { Order::TargetFirst, Order::ShooterFirst })
        {
            Rig<SystemsT> rig;
            rig.order = order;
            rig.targetHoldsGuard = false;
            rig.targetAim = turnedAwayAim();
            constexpr std::uint32_t spawn = 10u;
            constexpr float halfGap = 2.f;
            const float stepLength = rig.staticData.m_projectileStaticData.projectileSpeed * kDt;
            std::uint32_t firstContact = 0u;
            for (std::uint32_t t = spawn + 1u; t < spawn + 60u && firstContact == 0u; ++t)
            {
                const float separation = 2.f * halfGap - stepLength * float(2u * (t - spawn) - 1u);
                if (separation <= rig.query.projectileContact)
                    firstContact = t;
            }
            for (std::uint32_t t = 0u; t <= 60u; ++t)
            {
                rig.query.targetContact = alsoTarget && t >= firstContact;
                rig.step(t);
                if (t == spawn)
                {
                    rig.launch(0u, spawn, glm::vec3(0.f, 0.5f, halfGap), glm::vec3(0.f, 0.f, -1.f));
                    rig.launch(1u, spawn, glm::vec3(0.f, 0.5f, -halfGap), glm::vec3(0.f, 0.f, 1.f));
                }
            }
            trace.log += "--- arm\n" + rig.log;
            trace.outcome += " | firstContact=" + std::to_string(firstContact) + " " + rig.outcome();
        }
    }
    return trace;
}

template <template <typename, typename> class SystemsT>
Trace hardResync()
{
    Rig<SystemsT> rig;
    rig.targetHoldsGuard = false;
    rig.targetAim = turnedAwayAim();
    constexpr std::uint32_t L = 30u;
    constexpr std::uint32_t X = L + 6u;
    for (std::uint32_t t = 0u; t <= L; ++t)
    {
        rig.query.targetContact = t >= L;
        rig.step(t);
        if (t == L - 4u)
            rig.launch(0u, L - 4u, glm::vec3(0.f, 0.5f, 4.f), glm::vec3(0.f, 0.f, -1.f));
    }
    rig.query.targetContact = false;
    for (std::uint32_t t = X; t <= X + 2u; ++t)
        rig.step(t);
    return { rig.log, rig.outcome() };
}

template <template <typename, typename> class SystemsT>
Trace closedFormPositionOnNormalAndSkip()
{
    Rig<SystemsT> rig;
    rig.targetHoldsGuard = false;
    rig.targetAim = turnedAwayAim();
    constexpr std::uint32_t S = 10u;
    for (std::uint32_t t = 0u; t <= S; ++t)
    {
        rig.step(t);
        if (t == S)
            rig.launch(0u, S, glm::vec3(0.f, 0.5f, 4.f), glm::vec3(0.f, 0.f, -1.f));
    }
    rig.step(S + 1u);
    rig.step(S + 2u);
    rig.step(S + 3u, true, true, StepKind::Normal);
    rig.step(S + 5u, true, true, StepKind::Skip);
    return { rig.log, rig.outcome() };
}

template <template <typename, typename> class SystemsT>
Trace unintegratedShooterSlotFromALaterTick()
{
    Rig<SystemsT> rig;
    rig.targetHoldsGuard = false;
    rig.targetAim = turnedAwayAim();
    constexpr std::uint32_t S = 20u;
    for (std::uint32_t t = 0u; t < S - 2u; ++t)
        rig.step(t);
    rig.launch(0u, S, glm::vec3(0.f, 0.5f, 4.f), glm::vec3(0.f, 0.f, -1.f));
    rig.query.targetContact = true;
    rig.step(S - 2u, /*integrateShooter*/ false, true, StepKind::Normal, /*resim*/ true);
    rig.step(S - 1u, /*integrateShooter*/ false, true, StepKind::Normal, /*resim*/ true);
    for (std::uint32_t t = S; t <= S + 3u; ++t)
        rig.step(t, true, true, StepKind::Normal, /*resim*/ true);
    return { rig.log, rig.outcome() };
}

template <template <typename, typename> class SystemsT>
Trace unintegratedShooterRestoredSlot()
{
    Rig<SystemsT> rig;
    rig.targetHoldsGuard = false;
    rig.targetAim = turnedAwayAim();
    constexpr std::uint32_t S = 10u;
    constexpr std::uint32_t A = 20u;
    constexpr std::uint32_t R = 22u;
    for (std::uint32_t t = 0u; t < A; ++t)
        rig.step(t, /*integrateShooter*/ false);
    rig.launch(0u, S, glm::vec3(0.f, 0.5f, 4.f), glm::vec3(0.f, 0.f, -1.f));
    rig.query.targetContact = true;
    rig.step(A,      /*integrateShooter*/ false, true, StepKind::Normal, /*resim*/ true);
    rig.step(A + 1u, /*integrateShooter*/ false, true, StepKind::Normal, /*resim*/ true);
    rig.step(R,      true, true, StepKind::Normal, /*resim*/ true);
    rig.step(R + 1u, true, true, StepKind::Normal, /*resim*/ true);
    return { rig.log, rig.outcome() };
}
} // namespace projectile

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
using Exec    = NewSystems<Physics, Query>::Exec;
} // namespace walkOrder

TEST_CASE("HitDetectionSystems.TheRadialSystemWalksTheAttackersInAscendingId", "[DAttack][HitDetection]")
{
    using namespace walkOrder;
    StaticData staticData;
    staticData.m_movementStaticData.drivesBody = false;
    SimulationObjectStorage<SimulatableBrawler> storage;
    Physics phys;
    Query   query;
    Exec    exec = NewSystems<Physics, Query>::build(phys, query);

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
    using Systems = NewSystems<melee::Physics, melee::Query>;
    melee::Physics phys;
    melee::Query   query;
    Systems::Exec  exec = Systems::build(phys, query);
    CHECK(&exec.get<Systems::Radial>().physicsAdapter()     == &phys);
    CHECK(&exec.get<Systems::Radial>().queryAdapter()       == &query);
    CHECK(&exec.get<Systems::Projectile>().physicsAdapter() == &phys);
    CHECK(&exec.get<Systems::Projectile>().queryAdapter()   == &query);
}

TEST_CASE("HitDetectionSystems.SameAsTheOldSystem.MeleeStunExitInBothOrders", "[DAttack][HitDetection]")
{
    checkSame(melee::stunExitBothOrders<OldSystems>(), melee::stunExitBothOrders<NewSystems>(), "blocked:1");
}

TEST_CASE("HitDetectionSystems.SameAsTheOldSystem.MeleeGuardTurnedOnTheContactTick", "[DAttack][HitDetection]")
{
    checkSame(melee::guardTurnedOnTheContactTick<OldSystems>(), melee::guardTurnedOnTheContactTick<NewSystems>(),
              "blocked:1");
}

TEST_CASE("HitDetectionSystems.SameAsTheOldSystem.MeleeGuardBlockLiveAndReplay", "[DAttack][HitDetection]")
{
    checkSame(melee::guardBlockLiveAndReplay<OldSystems>(), melee::guardBlockLiveAndReplay<NewSystems>(),
              "inbound:hit0 blocked1");
}

TEST_CASE("HitDetectionSystems.SameAsTheOldSystem.MeleeDetectionRunsOnlyInThePreIntegratePass", "[DAttack][HitDetection]")
{
    checkSame(melee::detectionRunsOnlyInThePreIntegratePass<OldSystems>(),
              melee::detectionRunsOnlyInThePreIntegratePass<NewSystems>(), "hits:[t");
}

TEST_CASE("HitDetectionSystems.SameAsTheOldSystem.MeleeTargetUnregisteredMidSwing", "[DAttack][HitDetection]")
{
    const Trace oldRun = melee::targetUnregisteredMidSwing<OldSystems>();
    checkSame(oldRun, melee::targetUnregisteredMidSwing<NewSystems>(), "pre 2 radial overlaps: 1, attacker hits: 0");
    CHECK(oldRun.log.find("hits:[t2 r21 ") != std::string::npos);
}

TEST_CASE("HitDetectionSystems.SameAsTheOldSystem.ProjectileStunExitInBothOrders", "[BrawlerProjectile][HitDetection]")
{
    checkSame(projectile::stunExitArms<OldSystems>(0u), projectile::stunExitArms<NewSystems>(0u), "[o2 ");
}

TEST_CASE("HitDetectionSystems.SameAsTheOldSystem.ProjectileTheTickAfterTheStunExit", "[BrawlerProjectile][HitDetection]")
{
    checkSame(projectile::stunExitArms<OldSystems>(1u), projectile::stunExitArms<NewSystems>(1u), "[o4 ");
}

TEST_CASE("HitDetectionSystems.SameAsTheOldSystem.ProjectileCancelInBothOrders", "[BrawlerProjectile][HitDetection]")
{
    checkSame(projectile::cancelBothOrders<OldSystems>(), projectile::cancelBothOrders<NewSystems>(), "[o3 ");
}

TEST_CASE("HitDetectionSystems.SameAsTheOldSystem.ProjectileHardResync", "[BrawlerProjectile][HitDetection]")
{
    checkSame(projectile::hardResync<OldSystems>(), projectile::hardResync<NewSystems>(), "[o2 ");
}

TEST_CASE("HitDetectionSystems.SameAsTheOldSystem.ProjectileClosedFormPosition", "[BrawlerProjectile][HitDetection]")
{
    checkSame(projectile::closedFormPositionOnNormalAndSkip<OldSystems>(),
              projectile::closedFormPositionOnNormalAndSkip<NewSystems>(), " parent(60:");
}

TEST_CASE("HitDetectionSystems.SameAsTheOldSystem.ProjectileUnintegratedShooter", "[BrawlerProjectile][HitDetection]")
{
    SECTION("a slot from a later tick")
    {
        checkSame(projectile::unintegratedShooterSlotFromALaterTick<OldSystems>(),
                  projectile::unintegratedShooterSlotFromALaterTick<NewSystems>(), "[o2 ");
    }
    SECTION("a restored slot")
    {
        checkSame(projectile::unintegratedShooterRestoredSlot<OldSystems>(),
                  projectile::unintegratedShooterRestoredSlot<NewSystems>(), "[o2 ");
    }
}

} // namespace hitDetectionSystemsTests

#endif // WITH_LOW_LEVEL_TESTS
