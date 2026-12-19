// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

// ============================================================================
// THE HIT-ROUTING SYSTEM IS THE SINGLE RESOLVER  [movement-sim task 27]
//
// SUBJECT: `brawlerHitRouting::System::preIntegrate` (postIntegrate until og-netcode-v2-field-
// defects task 20 moved the pass into the consuming tick) -- specifically the part task 27 added. The
// routing pass already turned a radial overlap or a projectile impact into
// `wasHitThisTick` on the struck character's off-wire slice; it now turns it into the WHOLE
// reaction: kind, speed, direction and the lockout dwell.
//
// ⭐⭐ WHY HERE AND NOWHERE ELSE, and it is an ownership argument rather than a convenience.
// The dwell for a knockback is `max(lockoutDuration, knockbackSpeed / launchDecel)`. The machine
// cannot compute it -- `launchDecel` lives in `brawlerMovementSimulation::StaticData`, which the
// machine's `IntegrationUtils` does not receive, and task 16 turns such literals into ONE-TIME
// cvar reads, so a typed constant beside `kHitFlinchDuration` would be right on the day it shipped
// and silently wrong the day a cvar moved. The movement sim cannot compute it either: it never
// sees the attack table. The routing system is the ONE actor that already holds both, because
// the routing pass (`preIntegrate` since og-netcode-v2-field-defects task 20) receives the
// composite `simulatableBrawler::StaticData`. Resolving it here means
// NEITHER sub-simulation learns the other's constants.
//
// ⛔ THESE CASES DRIVE THE SYSTEM, NOT A COPY OF ITS ARITHMETIC. `resolveHitReaction` is a
// private static; every expectation below is built from the SHIPPED `HitReactionSpec` rows and the
// SHIPPED `launchDecel`, read off the same `simulatableBrawler::StaticData` the system is handed,
// so a retune moves both sides together and a case never asserts its own copy of a constant.
//
// TAGS: `[SimulatableBrawler]` is deliberate and it is NOT decoration -- it is the tag `[@og]`
// already whitelists (`OgTagAliases.cpp`), so these cases move the suite count because they are
// new cases and not because the filter was widened to admit them.
// ============================================================================

#include <memory>
#include <vector>

#include "catch_amalgamated.hpp"

#include "OGBrawler/Attacks/Projectile/ProjectileHitDetectionSystem.h"
#include "OGBrawler/Attack/BrawlerHitRoutingSystem.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "BrawlerTestInputs.h"
#include "OGBrawler/Attack/HitReaction.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGSimulation/SimulationObjectStorage.h"
#include "OGSimulation/StorageView.h"
#include "OGSimulation/SimulationTimeContext.h"
#include "OGSimulation/PhysicsBodyAdapter.h"
#include "OGSimulation/SpatialQueryAdapter.h"
#include "OGSimulation/PhysicsBodyState.h"
#include "OGSimulation/QueryGeometry.h"
#include "OGSimulation/SpatialQueryResult.h"
#include "OGSimulation/SimulationFrame.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

#include "glm/geometric.hpp"

namespace hitRoutingTests
{

constexpr float kDt = 1.f / 60.f;

// Two registered characters, the routing system, and the two handles a case needs to pose a hit:
// the attacker's projectile slots with their per-tick outcomes (`detectedThisTick[]`) and the target's inbound slice.
//
// ⚠ THE STORAGE IS THE PRODUCTION ONE. `brawlerHitRouting::System` takes a view of it, built by
// `makeSystemView` as the executor builds it [og-brawler-feature-separation P4a], and walks it by ascending id (D4), so a rig that
// handed it a hand-built vector would be testing a different walk order from the one that ships.
struct FRoutingRig
{
    simulatableBrawler::StaticData staticData;
    SimulationObjectStorage<SimulatableBrawler> storage;
    brawlerHitRouting::System system;

    FRoutingRig()
    {
        storage.add<SimulatableBrawler>(0u, SimulatableBrawler(staticData));
        storage.add<SimulatableBrawler>(1u, SimulatableBrawler(staticData));
        brawler(0u).setCharacterBindings({ BodyId{ 10u } });
        brawler(1u).setCharacterBindings({ BodyId{ 11u } });
        system.onCharacterRegistered(0u, makeSystemView<brawlerHitRouting::System::OnCharacterRegistered>(storage), staticData);
        system.onCharacterRegistered(1u, makeSystemView<brawlerHitRouting::System::OnCharacterRegistered>(storage), staticData);
    }

    SimulatableBrawler& brawler(unsigned int id) { return storage.get<SimulatableBrawler>(id); }

    BodyId rootBodyId(unsigned int id) { return brawler(id).getCharacterBindings().capsuleBodyId; }

    void setPosition(unsigned int id, glm::vec3 p)
    {
        brawler(id).editAllState().editState()
            .edit<brawlerMovementSimulation::State>().bodyState.position = p;
    }

    // Pose a projectile HIT the way brawlerHitDetection's projectile pass reports one: the slot is
    // in flight on the wire, and the pass's per-slot outcome (detectedThisTick) names the struck
    // character. [og-netcode-v2-field-defects task 17] Until task 17 this ended the wire slot
    // (endTick = a tick, endReason 2, hitRootBodyId) and routing matched that endTick against the
    // tick integrated last; routing now reads the outcome, and the pass is what resets it.
    void raiseProjectileHit(unsigned int attackerId, unsigned int targetId, glm::vec3 spawnDir)
    {
        auto& slot = brawler(attackerId).editAllState().editState()
            .edit<brawlerProjectileSimulation::State>().slots[0];
        slot.spawnTick = 1u;
        slot.spawnDir  = spawnDir;
        auto& detected = brawler(attackerId).editAllState().editDerivedState()
            .edit<brawlerProjectileSimulation::DerivedState>().detectedThisTick[0];
        detected.outcome          = brawlerProjectileSimulation::SlotOutcome::Hit;
        detected.struckRootBodyId = rootBodyId(targetId);
    }

    // [og-netcode-v2-field-defects task 20] The routing pass is preIntegrate of the step whose
    // integrate reads the slice. The tick is incidental to every branch since task 17.
    void route(std::uint32_t tick)
    {
        reportPosedHits();
        system.preIntegrate(SimulationTimeStep(tick, false, false, false, kDt),
                            makeSystemView<brawlerHitRouting::System::PreIntegrate>(storage), staticData);
    }

    // The same pass for an explicit step (a Skip, a Stall, a resim step).
    void routeStep(const SimulationTimeStep& step)
    {
        reportPosedHits();
        system.preIntegrate(step, makeSystemView<brawlerHitRouting::System::PreIntegrate>(storage), staticData);
    }

    // [og-brawler-feature-separation A12b] Routing applies only the hits the attacks REPORTED. In
    // production each attack's detection system reports them in its preIntegrate, after its
    // detection; this rig poses the detections by hand, so it reports them by hand before routing.
    // [og-brawler-feature-separation P5] It reports through the handles of a view built by `makeSystemView`
    // for the detection system's PreIntegrate, as the executor builds it.
    void reportPosedHits()
    {
        auto sorted = makeSystemView<brawlerProjectile::HitDetectionPreIntegrate>(storage).of<SimulatableBrawler>().sortedById();
        const brawlerAttack::HitTargets targets(sorted);
        for (auto& attacker : sorted)
            brawlerProjectile::reportHits(attacker, targets, staticData,
                attacker.deps.externalDerived.edit<brawlerHitRouting::derivedState::ReportedHits>());
    }

    const brawlerHitRouting::derivedState::InboundHit& inbound(unsigned int id)
    {
        return brawler(id).getAllState().getDerivedState()
            .get<brawlerHitRouting::derivedState::InboundHit>();
    }

    float launchDecel() const { return staticData.m_movementStaticData.launchDecel; }
};


} // namespace hitRoutingTests

TEST_CASE("HitRouting.KnockbackDwellIsTheLockoutWhenItOutlastsTheTravel", "[SimulatableBrawler][HitRouting]")
{
    using namespace hitRoutingTests;

    FRoutingRig rig;
    rig.staticData.m_projectile.m_projectileHitReaction = HitReactionSpec{ HitReactionKind::Knockback, 12.f, 0.5f };
    REQUIRE(0.5f > 12.f / rig.launchDecel());
    rig.setPosition(0u, glm::vec3(0.f));
    rig.setPosition(1u, glm::vec3(0.f, 0.f, -3.f));
    rig.raiseProjectileHit(0u, 1u, glm::vec3(1.f, 0.f, -0.f));
    rig.route(13u);

    const brawlerHitRouting::derivedState::InboundHit& slice = rig.inbound(1u);
    INFO("dwell=" << slice.flinchDuration << " lockout=0.5 travel=" << (12.f / rig.launchDecel()));
    REQUIRE(slice.wasHitThisTick);
    REQUIRE(slice.reactionKind == HitReactionKind::Knockback);
    REQUIRE(slice.knockbackSpeed == Catch::Approx(12.f).margin(1e-6f));
    REQUIRE(slice.flinchDuration == 0.5f);
}

// ---------------------------------------------------------------------------
// [og-brawler-feature-separation P4a] AN UNREGISTERED CHARACTER RECEIVES NO HIT. Routing forgets a
// character in `onCharacterUnregistered`, by its id since P4a (by its pointer before). Here the
// character stays in the storage and the shot's report still names its root body (a report resolves
// its target from the live bindings, not from routing's map), so only routing's map keeps the hit off it.
// ---------------------------------------------------------------------------
TEST_CASE("HitRouting.AnUnregisteredCharacterReceivesNoHit", "[SimulatableBrawler][HitRouting]")
{
    using namespace hitRoutingTests;

    FRoutingRig rig;
    rig.setPosition(0u, glm::vec3(0.f));
    rig.setPosition(1u, glm::vec3(0.f, 0.f, -3.f));

    // CONTROL: registered, the shot reaches it.
    rig.raiseProjectileHit(0u, 1u, glm::vec3(1.f, 0.f, -0.f));
    rig.route(13u);
    REQUIRE(rig.inbound(1u).wasHitThisTick);

    // THE CASE: unregistered through the hook and left in the storage; the same shot is reported on its root body.
    rig.system.onCharacterUnregistered(1u,
        makeSystemView<brawlerHitRouting::System::OnCharacterUnregistered>(rig.storage), rig.staticData);
    rig.raiseProjectileHit(0u, 1u, glm::vec3(1.f, 0.f, -0.f));
    rig.reportPosedHits();
    const brawlerHitRouting::derivedState::ReportedHits& reported =
        rig.brawler(0u).getAllState().getDerivedState().get<brawlerHitRouting::derivedState::ReportedHits>();
    REQUIRE(reported.events.size() == 1u);
    REQUIRE(reported.events[0].targetRootBodyId.value == rig.rootBodyId(1u).value);

    rig.system.preIntegrate(SimulationTimeStep(14u, false, false, false, kDt),
        makeSystemView<brawlerHitRouting::System::PreIntegrate>(rig.storage), rig.staticData);
    REQUIRE(reported.events.empty());
    REQUIRE_FALSE(rig.inbound(1u).wasHitThisTick);
}

// ---------------------------------------------------------------------------
// [og-brawler-feature-separation P5] ROUTING SKIPS A SELF-TARGETED EVENT ON ITS OWN. Both attacks' report functions
// skip a hit on the attacker before routing sees it, so a posed hit never reaches routing's own skip. Here the event
// is written straight into the attacker's ReportedHits, as a report function that lost its skip would write it.
// ---------------------------------------------------------------------------
TEST_CASE("HitRouting.ASelfTargetedReportedEventIsNotApplied", "[SimulatableBrawler][HitRouting]")
{
    using namespace hitRoutingTests;

    FRoutingRig rig;
    const HitReactionSpec spec{ HitReactionKind::Knockback, 12.f, 0.5f };
    brawlerHitRouting::derivedState::ReportedHits& reported =
        rig.brawler(0u).editAllState().editDerivedState().edit<brawlerHitRouting::derivedState::ReportedHits>();

    // CONTROL: the same event naming the other character's root body is applied to it.
    reported.events.push_back(brawlerAttack::HitEvent{ rig.rootBodyId(1u), spec, glm::vec2(1.f, 0.f), glm::vec3(1.f, 0.f, -0.f), 0u });
    rig.system.preIntegrate(SimulationTimeStep(13u, false, false, false, kDt),
        makeSystemView<brawlerHitRouting::System::PreIntegrate>(rig.storage), rig.staticData);
    REQUIRE(rig.inbound(1u).wasHitThisTick);
    REQUIRE_FALSE(rig.inbound(0u).wasHitThisTick);

    // THE CASE: the attacker's own root body.
    reported.events.push_back(brawlerAttack::HitEvent{ rig.rootBodyId(0u), spec, glm::vec2(1.f, 0.f), glm::vec3(1.f, 0.f, -0.f), 0u });
    rig.system.preIntegrate(SimulationTimeStep(14u, false, false, false, kDt),
        makeSystemView<brawlerHitRouting::System::PreIntegrate>(rig.storage), rig.staticData);
    REQUIRE(reported.events.empty());
    REQUIRE_FALSE(rig.inbound(0u).wasHitThisTick);
}


#endif // WITH_LOW_LEVEL_TESTS
