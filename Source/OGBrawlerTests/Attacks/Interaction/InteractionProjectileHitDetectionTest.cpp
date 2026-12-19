// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

// ============================================================================
// PROJECTILE HIT DETECTION MUST NOT DEPEND ON WHICH CHARACTER INTEGRATES FIRST
// [og-netcode-v2-field-defects task 17]
//
// SUBJECT: the projectile's cross-character reads, which task 9 left inside the SHOOTER's
// integrate: the overlap of each live slot (it sees the target's guard shape only if the target's
// integrate has already enabled it this tick), the target's guard transform, and the other
// projectiles' bodies (the projectile-vs-projectile cancel). Task 17 moves all three into
// the hit detection system's preIntegrate walk (now brawlerProjectile::HitDetectionSystem's).
//
// THE RIG. Two production SimulatableBrawlers in the production storage and the production systems
// executor (detection, then routing). One tick is `pre(t)`, both integrates in the order the case
// chooses (either may be left out, which is what a resim NoSlot row does), then `post(t)`. A sample
// is taken after `post(t)`: the end of tick t.
//   * `ProjectilePhysics` records every body transform written and returns it on read, so the
//     target's guard transform and the projectile bodies are where the sub-simulations put them.
//     Every projectile body starts PARKED, as the pool leaves an unused slot.
//   * `ProjectileQuery` records each query volume's parent transform, tracks the target guard
//     shape's enable bit, and answers a projectile volume's overlap with:
//       - the TARGET (brawler 1), for a volume of the SHOOTER's (brawler 0's), while
//         `targetContact` is set: its guard (if enabled) FIRST, then its body.
//         A guard facing the shot stands in front of the body; the projectile takes the FIRST
//         non-parent entry, so the order is the rig's model of that.
//         [og-ground-aligned-attacks task 20b] The order no longer decides a block: the struck
//         character's guard entry decides wherever it is listed (BrawlerProjectileHitDetection.h
//         `guardEntryOf`). The cases at the end of BrawlerProjectileHitDetectionTest.cpp run both orders on a scripted report.
//       - every OTHER projectile body within `projectileContact` of the volume that is not parked.
//         Body transforms are read as last written, so a body parked mid-pass disappears from
//         every later query: the physics-thread write model.
//   Contact with the target is SCHEDULED, as in every melee rig here. Projectile-vs-projectile
//   contact is a distance, because both positions are closed-form.
//
// These cases are written against APIs both the pre-task and the post-task tree compile
// (the slot's wire fields, the inbound slice, the machine), so the same file measures RED and GREEN.
//
// TAGS: `[SimulatableBrawler]` is in the `[@og]` whitelist; `[HitDetection]` is not.
// ============================================================================

#include "catch_amalgamated.hpp"

#include "OGBrawler/Attacks/Projectile/ProjectileHitDetectionSystem.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileHitDetection.h"
#include "OGBrawler/Attack/BrawlerHitRoutingSystem.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "../../BrawlerTestInputs.h"
#include "../../BrawlerSimulationMocks.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/Attacks/Radial/DAttackDirectionClassifier.h"
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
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
#include <array>
#include <cstdio>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "glm/geometric.hpp"
#include "glm/gtc/constants.hpp"
#include "glm/gtc/matrix_transform.hpp"

namespace projectileDetectionTests
{
namespace
{

constexpr float kDt = 1.f / 60.f;

constexpr std::uint32_t kShooterRoot      = 20u;   // brawler 0
constexpr std::uint32_t kTargetRoot       = 21u;   // brawler 1
constexpr std::uint32_t kTargetGuardBody  = 22u;
constexpr std::uint32_t kTargetGuardShape = 23u;
constexpr std::uint32_t kSlots            =
    static_cast<std::uint32_t>(brawlerProjectileSimulation::kMaxProjectilePoolSize);
// Brawler b's slot k: query volume kVolume + 3b + k, body kBody + 3b + k.
constexpr std::uint32_t kVolume = 60u;
constexpr std::uint32_t kBody   = 70u;

inline BodyId        projectileBody(unsigned int brawler, std::uint32_t slot)   { return BodyId{ kBody + kSlots * brawler + slot }; }
inline QueryVolumeId projectileVolume(unsigned int brawler, std::uint32_t slot) { return QueryVolumeId{ kVolume + kSlots * brawler + slot }; }
inline BodyId        rootOf(unsigned int brawler) { return BodyId{ brawler == 0u ? kShooterRoot : kTargetRoot }; }

// A guard that faces the shooter exactly when the shot travels along -blockingAim().
inline glm::vec3 blockingAim()   { return glm::vec3(-std::sin(0.5f), 0.f, std::cos(0.5f)); }
inline glm::vec3 shotDirection() { return -blockingAim(); }
inline glm::vec3 turnedAwayAim() { return glm::vec3(0.f, 0.f, -1.f); }

inline bool isParked(const glm::mat4& m) { return simFrame::height(glm::vec3(m[3])) < -10.f; }

struct ProjectilePhysics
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
static_assert(PhysicsBodyAdapter<ProjectilePhysics>);

struct ProjectileQuery
{
    const ProjectilePhysics* physics = nullptr;
    bool  targetContact     = false;
    bool  guardShapeEnabled = false;
    float projectileContact = 0.f;
    std::map<std::uint32_t, glm::mat4> volumeParents;
    std::vector<std::pair<std::uint32_t, glm::mat4>> parentWrites;   // every call, in order
    mutable int projectileOverlapCalls = 0;

    SpatialQueryReport overlap(const std::vector<QueryVolumeId>& volumeIds) const
    {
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

        // Only the SHOOTER's (brawler 0's) shots reach the target; brawler 1 IS the target.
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
            SpatialQueryHit projectile{};
            projectile.objectPosition   = p;
            projectile.bodyId           = BodyId{ b };
            projectile.rootBodyId       = rootOf((b - kBody) / kSlots);
            projectile.objectCategories = CollisionCategories::single(collisionCategory::projectile);
            report.hits.push_back(projectile);
        }
        return report;
    }
    SweepHit sweep(QueryVolumeId, const glm::mat4&, const glm::vec3&) const { return SweepHit{}; }
    void setVolumeParentTransform(QueryVolumeId id, const glm::mat4& m)
    {
        volumeParents[id.value] = m;
        parentWrites.emplace_back(id.value, m);
    }
    void enableShape(ShapeId id)  { if (id == ShapeId{ kTargetGuardShape }) guardShapeEnabled = true; }
    void disableShape(ShapeId id) { if (id == ShapeId{ kTargetGuardShape }) guardShapeEnabled = false; }
};
static_assert(SpatialQueryAdapter<ProjectileQuery>);

using Detection = brawlerProjectile::HitDetectionSystem<ProjectilePhysics, ProjectileQuery>;

enum class Order { TargetFirst, ShooterFirst };

struct Sample
{
    DAttackState  shooterMachine = DAttackState::Idle;
    DAttackState  targetMachine  = DAttackState::Idle;
    std::uint32_t endTick[2]     = { 0u, 0u };   // slot 0 of brawler 0 and of brawler 1
    unsigned int  endReason[2]   = { 0u, 0u };
    bool          targetHitAfterPre     = false;  // routed onto the target's slice by pre(t)
    // [og-attackstatetransition-cleanup task 4] `shooterBlockedAfterPre` is gone with
    // wasProjectileBlockedThisTick: a block routes nothing onto the shooter's slice any more.
    bool          shooterHitAfterPre    = false;
};

struct Rig
{
    using Exec = SimulationSystemsExecutor<SimulatableList<SimulatableBrawler>,
        simulatableBrawler::StaticData, Detection, brawlerHitRouting::System>;

    simulatableBrawler::StaticData staticData;
    SimulationObjectStorage<SimulatableBrawler> storage;
    ProjectilePhysics phys;
    ProjectileQuery   query;
    Exec              exec{ std::piecewise_construct, Detection(phys, query), brawlerHitRouting::System{} };

    Order order = Order::TargetFirst;
    bool  stunTargetOnTickZero = false;
    glm::vec3 targetAim = blockingAim();
    bool  targetHoldsGuard = true;
    std::vector<Sample> samples;   // index == tick, for the ticks run() stepped

    Rig()
    {
        staticData.m_movementStaticData.drivesBody = false;
        query.physics = &phys;
        // The projectile's collider against a projectile body (PhysicsSetup::body, a 30 cm sphere).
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

    // Launch slot 0 of `b` as the pool's spawn does on `spawnTick`: the wire slot, and the body
    // snapped to the launch position.
    void launch(unsigned int b, std::uint32_t spawnTick, glm::vec3 spawnPos, glm::vec3 spawnDir)
    {
        auto& slot = brawler(b).editAllState().editState()
            .edit<brawlerProjectileSimulation::State>().slots[0];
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

    // The stun the field capture opens with, delivered the way routing delivers it: tick 0's
    // pre-integrate pass has reset the slice, so it is seeded after that pass and before the
    // machine reads it.
    void seedStun()
    {
        const HitReactionSpec& stun = staticData.m_hitReactions[dAttackDirection::kForwardSequenceId].reaction;
        auto& slice = brawler(1u).editAllState().editDerivedState()
            .edit<brawlerHitRouting::derivedState::InboundHit>();
        slice.wasHitThisTick = true;
        slice.reactionKind   = stun.kind;
        slice.flinchDuration = stun.lockoutDuration;
    }

    const brawlerHitRouting::derivedState::InboundHit& inbound(unsigned int id)
    {
        return brawler(id).getAllState().getDerivedState().get<brawlerHitRouting::derivedState::InboundHit>();
    }

    // One step: pre(t), the integrates (in `order`, skipping any left out), post(t).
    void step(std::uint32_t t, bool integrateShooter = true, bool integrateTarget = true,
              StepKind kind = StepKind::Normal, bool resim = false)
    {
        const SimulationTimeStep s(t, resim, kind, kDt);
        exec.firePreIntegrate(s, storage, staticData, /*isAuthority*/ !resim);
        Sample sample{};
        sample.targetHitAfterPre      = inbound(1u).wasHitThisTick;
        sample.shooterHitAfterPre     = inbound(0u).wasHitThisTick;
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

        exec.firePostIntegrate(s, storage, staticData, /*isAuthority*/ !resim);

        const auto& shooterState = brawler(0u).getAllState().getState();
        const auto& targetState  = brawler(1u).getAllState().getState();
        sample.shooterMachine = shooterState.get<dAttackMachineSimulation::State>().m_currentState;
        sample.targetMachine  = targetState.get<dAttackMachineSimulation::State>().m_currentState;
        const auto& a = shooterState.get<brawlerProjectileSimulation::State>().slots[0];
        const auto& b = targetState.get<brawlerProjectileSimulation::State>().slots[0];
        sample.endTick[0] = a.endTick;  sample.endReason[0] = a.endReason;
        sample.endTick[1] = b.endTick;  sample.endReason[1] = b.endReason;
        if (samples.size() <= t)
            samples.resize(t + 1u);
        samples[t] = sample;
    }

    const Sample& at(std::uint32_t t) const { return samples.at(t); }

    int routedTargetHits() const
    {
        int n = 0;
        for (const Sample& s : samples) if (s.targetHitAfterPre) ++n;
        return n;
    }
};

inline const char* name(DAttackState s) { return dAttackMachineSimulation::dAttackStateName(s); }

// The target alone, stunned on tick 0 and holding its guard: the first tick its machine reads Idle.
inline std::uint32_t measureFirstIdleTick()
{
    Rig rig;
    rig.stunTargetOnTickZero = true;
    for (std::uint32_t t = 0u; t < 200u; ++t)
    {
        rig.step(t);
        if (t > 0u && rig.at(t).targetMachine == DAttackState::Idle)
            return t;
    }
    return 0u;
}

struct ArmResult
{
    unsigned int  endReason = 0u;
    std::uint32_t endTick   = 0u;
    DAttackState  targetAtC   = DAttackState::Idle;
    DAttackState  targetAtC1  = DAttackState::Idle;
    DAttackState  shooterAtC  = DAttackState::Idle;
    DAttackState  shooterAtC1 = DAttackState::Idle;
    int           routedHits  = 0;
    int           blocksEnded = 0;   // ticks on which the shooter's slot ended BLOCKED (endReason 4); was routedBlocks
    std::string   describe() const
    {
        return "endReason=" + std::to_string(endReason) + " endTick=" + std::to_string(endTick)
             + " target C/C+1=" + name(targetAtC) + "/" + name(targetAtC1)
             + " shooter C/C+1=" + name(shooterAtC) + "/" + name(shooterAtC1)
             + " routedHits=" + std::to_string(routedHits)
             + " blocksEnded=" + std::to_string(blocksEnded);
    }
};

// The shot is in flight from well before C; contact with the target is scheduled from C on.
inline ArmResult runOrderSwapArm(Order order, std::uint32_t C)
{
    Rig rig;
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
    ArmResult r;
    r.endReason   = rig.at(C + 3u).endReason[0];
    r.endTick     = rig.at(C + 3u).endTick[0];
    r.targetAtC   = rig.at(C).targetMachine;
    r.targetAtC1  = rig.at(C + 1u).targetMachine;
    r.shooterAtC  = rig.at(C).shooterMachine;
    r.shooterAtC1 = rig.at(C + 1u).shooterMachine;
    for (std::uint32_t t = 0u; t < rig.samples.size(); ++t)
    {
        const Sample& s = rig.samples[t];
        if (s.targetHitAfterPre) ++r.routedHits;
        if (s.endTick[0] == t && s.endReason[0] == 4u) ++r.blocksEnded;
    }
    return r;
}

} // namespace
} // namespace projectileDetectionTests

using namespace projectileDetectionTests;

// ---------------------------------------------------------------------------
// ⭐ THE ORDER-SWAP LLT (task 17 AC 1). The projectile reaches the target on the target's FIRST
// Idle tick after a stun, the guard held and facing the shot. Both integrate orders must give the
// same slot outcome and the same routed reaction.
// PRE-TASK (RED, "today: 2 vs 4"): target-first, the target's integrate enables the guard before
// the shooter's integrate queries -> blocked (4); shooter-first, the guard is still off -> hit (2).
// TASK 17: detection runs in pre(C) against the state integrate(C-1) left, where the target is still
// stunned and its guard off: a HIT in both arms, reacted to in integrate(C). That is melee's
// convention for the same physical moment (the reaction reads the world as the previous tick's
// physics step left it).
// ---------------------------------------------------------------------------
TEST_CASE("HitDetection.Projectile.StunExitTickOutcomeIsIndependentOfIntegrateOrder",
          "[SimulatableBrawler][HitDetection]")
{
    const std::uint32_t firstIdle = measureFirstIdleTick();
    INFO("target's first Idle tick after the stun = " << firstIdle);
    REQUIRE(firstIdle > 6u);

    const ArmResult targetFirst  = runOrderSwapArm(Order::TargetFirst,  firstIdle);
    const ArmResult shooterFirst = runOrderSwapArm(Order::ShooterFirst, firstIdle);
    INFO("arm 1 (target first):  " << targetFirst.describe());
    INFO("arm 2 (shooter first): " << shooterFirst.describe());

    CHECK(targetFirst.endReason   == shooterFirst.endReason);
    CHECK(targetFirst.endTick     == shooterFirst.endTick);
    CHECK(targetFirst.targetAtC   == shooterFirst.targetAtC);
    CHECK(targetFirst.targetAtC1  == shooterFirst.targetAtC1);
    CHECK(targetFirst.shooterAtC1 == shooterFirst.shooterAtC1);
    CHECK(targetFirst.routedHits  == shooterFirst.routedHits);
    // The outcome itself: a hit on C, reacted to in integrate(C).
    CHECK(targetFirst.endReason  == 2u);
    CHECK(targetFirst.endTick    == firstIdle);
    CHECK(targetFirst.targetAtC  == DAttackState::HitFlinch);
    CHECK(shooterFirst.targetAtC == DAttackState::HitFlinch);
    CHECK(targetFirst.routedHits == 1);
    CHECK(targetFirst.blocksEnded == 0);
}

// One tick later the guard is up in the state integrate(C) left, so both arms BLOCK, and the
// shooter recoils in the same step. [og-attackstatetransition-cleanup task 4] It no longer recoils
// (machine G-04 retired): the shooter stays Idle, and the block shows only as the slot's endReason 4. Not RED on the pre-task tree (the guard is up for both orders
// there too); it pins the block side of the same convention.
TEST_CASE("HitDetection.Projectile.TheTickAfterTheStunExitBlocksInBothOrders",
          "[SimulatableBrawler][HitDetection]")
{
    const std::uint32_t firstIdle = measureFirstIdleTick();
    REQUIRE(firstIdle > 6u);
    const std::uint32_t C = firstIdle + 1u;

    const ArmResult targetFirst  = runOrderSwapArm(Order::TargetFirst,  C);
    const ArmResult shooterFirst = runOrderSwapArm(Order::ShooterFirst, C);
    INFO("arm 1 (target first):  " << targetFirst.describe());
    INFO("arm 2 (shooter first): " << shooterFirst.describe());

    CHECK(targetFirst.endReason == 4u);
    CHECK(shooterFirst.endReason == 4u);
    CHECK(targetFirst.endTick == C);
    CHECK(shooterFirst.endTick == C);
    CHECK(targetFirst.blocksEnded == 1);
    CHECK(shooterFirst.blocksEnded == 1);
    CHECK(targetFirst.routedHits == 0);
    CHECK(shooterFirst.shooterAtC1 == targetFirst.shooterAtC1);
    CHECK(targetFirst.shooterAtC1 == DAttackState::Idle);
}


#endif // WITH_LOW_LEVEL_TESTS
