// SPDX-License-Identifier: BUSL-1.1
// docs/InteractionAttackStateTransitionTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "../../BrawlerTestInputs.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attack/AttackId.h"
#include "OGBrawler/Attacks/Radial/DAttackDirectionClassifier.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
#include "OGBrawler/Attack/BrawlerHitRoutingSystem.h"
#include "OGBrawler/Attack/HitTargets.h"
#include "OGBrawler/Attacks/Projectile/ProjectileHitDetectionSystem.h"
#include "OGBrawler/Attacks/Projectile/ProjectileHitReport.h"
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSequence.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/InputSequence/GameMotions.h"
#include "OGBrawler/OGBrawlerLog.h"
#include "OGSimulation/PhysicsBodyAdapter.h"
#include "OGSimulation/SpatialQueryAdapter.h"
#include "OGSimulation/PhysicsBodyState.h"
#include "OGSimulation/QueryGeometry.h"
#include "OGSimulation/SpatialQueryResult.h"
#include "OGSimulation/SimulationObjectStorage.h"
#include "OGSimulation/SimulatableList.h"
#include "OGSimulation/StorageView.h"
#include "OGSimulation/SimulationFrame.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace attackTransitionTests
{
namespace
{

struct MockPhysicsAdapter
{
    glm::mat4 getBodyTransform(BodyId) const { return glm::mat4(1.f); }
    void setBodyTransform(BodyId, const glm::mat4&) {}
    void addBodyTorque(BodyId, const glm::vec3&) {}
    void setBodyAngularVelocity(BodyId, const glm::vec3&) {}
    void setBodyLinearVelocity(BodyId, const glm::vec3&) {}
    void addBodyAcceleration(BodyId, const glm::vec3&) {}
    void addBodyVelocityChange(BodyId, const glm::vec3&) {}
    glm::vec3 getBodyInertiaTensor(BodyId) const { return glm::vec3(1.f); }
    PhysicsBodyState captureBodyState(BodyId) const { return PhysicsBodyState{}; }
};

static_assert(PhysicsBodyAdapter<MockPhysicsAdapter>);

struct MockSpatialQueryAdapter
{
    SpatialQueryReport overlap(const std::vector<QueryVolumeId>&) const { return {}; }
    SweepHit sweep(QueryVolumeId, const glm::mat4&, const glm::vec3&) const { return SweepHit{}; }
    void setVolumeParentTransform(QueryVolumeId, const glm::mat4&) {}
    void enableShape(ShapeId) {}
    void disableShape(ShapeId) {}
};

static_assert(SpatialQueryAdapter<MockSpatialQueryAdapter>);

inline float degrees(float d)
{
    return d * inputSequence::pi / 180.f;
}

inline glm::vec3 stickAt(const glm::vec3& aim, float aimRelativeAngle)
{
    const glm::vec3 forward = glm::normalize(simFrame::flatten(aim));
    const glm::vec3 right = simFrame::fromForwardRight(
        glm::vec2(simFrame::forwardRight(forward).y, -simFrame::forwardRight(forward).x), 0.f);
    return std::cos(aimRelativeAngle) * forward + std::sin(aimRelativeAngle) * right;
}

struct TickRecord
{
    std::uint32_t tick = 0u;
    DAttackState  state = DAttackState::Idle;
    unsigned int  activeSequence = InvalidAttackSequenceId;
    unsigned int  queuedSequence = InvalidAttackSequenceId;
    std::uint32_t attackEndTick = 0u;
    bool          fired = false;
    bool          spawned = false;
};

struct FAttackRig
{
    static constexpr float kDt = 1.f / 60.f;

    simulatableBrawler::StaticData              staticData;
    SimulationObjectStorage<SimulatableBrawler> storage;
    brawlerHitRouting::System                   routing;
    SimulatableBrawler&                         character;
    MockPhysicsAdapter                          physAdapter;
    MockSpatialQueryAdapter                     queryAdapter;

    float         dt = kDt;
    glm::vec3     aim = glm::vec3(0.f, 0.f, -1.f);
    glm::vec3     moveWorld{ 0.f, 0.f, 0.f };
    glm::vec2     moveStick{ 0.f, 0.f };
    std::uint32_t nextTick = 1u;

    std::vector<std::string>              logLines;
    std::function<void(const char*)>      previousSink;
    std::vector<TickRecord>               history;
    std::set<std::uint32_t>               spawnTicksSeen;
    std::uint32_t                         slotReuses = 0u;
    bool                                  blockLiveShotOnNextTick = false;
    int                                   lastBlockedSlot = -1;
    brawlerProjectileSimulation::ProjectileSlot blockedSlotAtTheBlockTick;

    static SimulatableBrawler& addShooter(SimulationObjectStorage<SimulatableBrawler>& into,
                                          const simulatableBrawler::StaticData& data)
    {
        into.add<SimulatableBrawler>(0u, SimulatableBrawler(data));
        return into.get<SimulatableBrawler>(0u);
    }

    FAttackRig()
        : character(addShooter(storage, staticData))
        , previousSink(::ogblog::g_sink)
    {
        character.setCharacterBindings({ BodyId{ 1 } });
        routing.onCharacterRegistered(0u, makeSystemView<brawlerHitRouting::System::OnCharacterRegistered>(storage), staticData);
        ::ogblog::setGlobal([this](const char* line) { logLines.emplace_back(line); });
    }

    ~FAttackRig()
    {
        ::ogblog::setGlobal(std::move(previousSink));
    }

    FAttackRig(const FAttackRig&) = delete;
    FAttackRig& operator=(const FAttackRig&) = delete;

    const dAttackMachineSimulation::State& machine() const
    {
        return character.getAllState().getState().get<dAttackMachineSimulation::State>();
    }

    const dAttackRadialSimulation::State& radial() const
    {
        return character.getAllState().getState().get<dAttackRadialSimulation::State>();
    }

    const brawlerProjectileSimulation::State& projectiles() const
    {
        return character.getAllState().getState().get<brawlerProjectileSimulation::State>();
    }

    std::uint32_t commitmentTicks() const
    {
        return dAttackMachineSimulation::swingTickCount(kHadoukenCommitmentSeconds, dt);
    }

    void holdStick(float aimRelativeAngle)
    {
        moveWorld = stickAt(aim, aimRelativeAngle);
        moveStick = simFrame::forwardRight(moveWorld);
    }

    void holdStickOffBack(float offsetFromBack)
    {
        holdStick(inputSequence::angle::Back + offsetFromBack);
    }

    void releaseStick()
    {
        moveWorld = glm::vec3(0.f);
        moveStick = glm::vec2(0.f);
    }

    std::size_t logLinesContaining(const std::string& needle) const
    {
        std::size_t n = 0u;
        for (const std::string& line : logLines)
            n += line.find(needle) != std::string::npos ? 1u : 0u;
        return n;
    }

    TickRecord tick(bool attackLeft, bool attackRight, std::uint32_t triggeredActionId = 0u)
    {
        const std::uint32_t t = nextTick++;

        std::vector<std::uint32_t> slotSpawnTicksBefore;
        for (const brawlerProjectileSimulation::ProjectileSlot& slot : projectiles().slots)
            slotSpawnTicksBefore.push_back(slot.spawnTick);

        simulatableBrawler::PlayerInput input = brawlerTestInputs::make({
            .aimDirection       = aim,
            .attackLeft         = attackLeft,
            .attackRight        = attackRight,
            .moveStick          = moveStick,
            .moveDirectionWorld = moveWorld,
            .triggeredActionId  = triggeredActionId });
        const SimulationTimeStep step(t, false, false, false, dt);
        const bool blockThisTick = blockLiveShotOnNextTick;
        if (blockThisTick)
            poseBlockOfNewestLiveShot(step);
        character.integrate(step, input, physAdapter, queryAdapter, staticData);
        if (blockThisTick)
            blockedSlotAtTheBlockTick = projectiles().slots[lastBlockedSlot];
        character.editAllState().editDerivedState()
            .edit<brawlerHitRouting::derivedState::InboundHit>() = brawlerHitRouting::derivedState::InboundHit{};
        character.editAllState().editDerivedState()
            .edit<brawlerProjectileSimulation::DerivedState>().detectedThisTick.fill(
                brawlerProjectileSimulation::SlotDetection{});

        TickRecord record;
        record.tick           = t;
        record.state          = machine().m_currentState;
        record.activeSequence = machine().m_activeAttackSequence;
        record.queuedSequence = machine().m_queuedAttackSequence;
        record.attackEndTick  = machine().m_attackEndTick;
        record.fired          = record.state == DAttackState::Attacking
                                && record.activeSequence == kHadoukenSequenceSentinel
                                && machine().m_timeInCurrentState == 0.f;

        const auto& slots = projectiles().slots;
        for (std::size_t i = 0; i < slots.size(); ++i)
        {
            if (slots[i].spawnTick == t)
            {
                record.spawned = true;
                spawnTicksSeen.insert(t);
                slotReuses += slotSpawnTicksBefore[i] != 0u ? 1u : 0u;
            }
        }

        history.push_back(record);
        return record;
    }

    void poseBlockOfNewestLiveShot(const SimulationTimeStep& step)
    {
        blockLiveShotOnNextTick = false;
        lastBlockedSlot = -1;
        const auto& slots = projectiles().slots;
        for (std::size_t i = 0; i < slots.size(); ++i)
            if (slots[i].isAlive(step.getTick()) && slots[i].spawnTick < step.getTick()
                && (lastBlockedSlot < 0 || slots[i].spawnTick > slots[lastBlockedSlot].spawnTick))
                lastBlockedSlot = static_cast<int>(i);
        REQUIRE(lastBlockedSlot >= 0);

        const brawlerProjectileSimulation::ProjectileSlot& slot = slots[lastBlockedSlot];
        brawlerProjectileSimulation::SlotDetection& detected = character.editAllState().editDerivedState()
            .edit<brawlerProjectileSimulation::DerivedState>().detectedThisTick[lastBlockedSlot];
        detected.outcome            = brawlerProjectileSimulation::SlotOutcome::BlockedByGuard;
        detected.struckRootBodyId   = BodyId{ 2 };
        detected.targetRootPosition = slot.spawnPos + slot.spawnDir * 3.f;
        detected.objectPosition     = detected.targetRootPosition - slot.spawnDir * 0.4f;
        auto sorted = makeSystemView<brawlerProjectile::HitDetectionPreIntegrate>(storage).of<SimulatableBrawler>().sortedById();
        brawlerProjectile::reportHits(sorted.front(), brawlerAttack::HitTargets(sorted), staticData,
            sorted.front().deps.externalDerived.edit<brawlerHitRouting::derivedState::ReportedHits>());
        routing.preIntegrate(step, makeSystemView<brawlerHitRouting::System::PreIntegrate>(storage), staticData);
    }

    const brawlerProjectileSimulation::ProjectileSlot& blockedSlot() const
    {
        REQUIRE(lastBlockedSlot >= 0);
        return blockedSlotAtTheBlockTick;
    }

    bool everIn(DAttackState state) const
    {
        return std::any_of(history.begin(), history.end(),
                           [state](const TickRecord& r) { return r.state == state; });
    }

    std::vector<std::uint32_t> firedTicks() const
    {
        std::vector<std::uint32_t> ticks;
        for (const TickRecord& r : history)
            if (r.fired)
                ticks.push_back(r.tick);
        return ticks;
    }

    std::vector<std::uint32_t> spawnedTicks() const
    {
        std::vector<std::uint32_t> ticks;
        for (const TickRecord& r : history)
            if (r.spawned)
                ticks.push_back(r.tick);
        return ticks;
    }

    std::vector<std::uint32_t> realSequenceTicks() const
    {
        std::vector<std::uint32_t> ticks;
        for (const TickRecord& r : history)
            if (isRealAttackSequence(r.activeSequence) || isRealAttackSequence(r.queuedSequence))
                ticks.push_back(r.tick);
        return ticks;
    }

    void run(std::uint32_t ticks, bool attackLeft, bool attackRight)
    {
        for (std::uint32_t i = 0; i < ticks; ++i)
            tick(attackLeft, attackRight);
    }

    std::vector<unsigned int> swingSequences() const
    {
        std::vector<unsigned int> swings;
        const TickRecord* previous = nullptr;
        for (const TickRecord& r : history)
        {
            const bool swinging = r.state == DAttackState::Attacking && isRealAttackSequence(r.activeSequence);
            const bool wasSwinging = previous != nullptr
                && previous->state == DAttackState::Attacking
                && isRealAttackSequence(previous->activeSequence);
            if (swinging && (!wasSwinging
                             || previous->activeSequence != r.activeSequence
                             || previous->attackEndTick != r.attackEndTick))
                swings.push_back(r.activeSequence);
            previous = &r;
        }
        return swings;
    }

    std::vector<unsigned int> queuedSequences() const
    {
        std::vector<unsigned int> queued;
        for (const TickRecord& r : history)
            if (r.queuedSequence != InvalidAttackSequenceId
                && (queued.empty() || queued.back() != r.queuedSequence))
                queued.push_back(r.queuedSequence);
        return queued;
    }

    std::string trace() const
    {
        std::string text;
        for (const TickRecord& r : history)
        {
            text += std::to_string(r.tick) + ":" + dAttackMachineSimulation::dAttackStateName(r.state)
                  + "/" + (r.activeSequence == kHadoukenSequenceSentinel ? std::string("H")
                           : r.activeSequence == InvalidAttackSequenceId ? std::string("-")
                           : std::to_string(r.activeSequence))
                  + (r.queuedSequence != InvalidAttackSequenceId ? "q" + std::to_string(r.queuedSequence) : std::string())
                  + (r.spawned ? "*" : "") + " ";
        }
        return text;
    }
};

inline constexpr float kRightOfAim = inputSequence::pi / 2.f;
inline constexpr float kLeftOfAim  = -inputSequence::pi / 2.f;

inline constexpr unsigned int kAuthoredRightFollowUp = 2u;
inline constexpr unsigned int kAuthoredLeftFollowUp  = 3u;

inline unsigned int authoredFollowUpOf(unsigned int side)
{
    return side == dAttackDirection::kRightSequenceId ? kAuthoredRightFollowUp : kAuthoredLeftFollowUp;
}

inline float sideAngle(unsigned int side)
{
    return side == dAttackDirection::kRightSequenceId ? kRightOfAim : kLeftOfAim;
}

inline unsigned int classified(const FAttackRig& rig)
{
    return dAttackDirection::classify(rig.aim, rig.moveWorld, rig.moveStick);
}

inline constexpr std::uint32_t kSwingRunTicks = 200u;
inline constexpr float kFollowUpWindowSeconds = 0.3f;

inline std::uint32_t fireAndSettle(FAttackRig& rig)
{
    rig.holdStickOffBack(0.f);
    rig.tick(false, true, inputSequence::kHadoukenActionId);
    rig.releaseStick();
    const std::uint32_t idleTick = 1u + rig.commitmentTicks();
    while (rig.nextTick <= idleTick + 2u)
        rig.tick(false, false);
    return idleTick;
}

} // namespace
} // namespace attackTransitionTests

TEST_CASE("DAttack.AttackTransitions.BackConeIsTheMatchersCone", "[DAttack][AttackTransitions]")
{
    using namespace attackTransitionTests;

    const float inside  = degrees(15.f);
    const float outside = degrees(30.f);
    REQUIRE(inside > dAttackDirection::kBackpedalConeHalfAngle);
    REQUIRE(inside < kBackShortcutStep.angleTolerance);
    REQUIRE(outside > kBackShortcutStep.angleTolerance);
    REQUIRE(outside < inputSequence::pi - dAttackDirection::kForwardConeHalfAngle);

    for (const float sign : { 1.f, -1.f })
    {
        {
            FAttackRig rig;
            rig.holdStickOffBack(sign * inside);
            const unsigned int classified =
                dAttackDirection::classify(rig.aim, rig.moveWorld, rig.moveStick);
            const TickRecord r = rig.tick(false, true);
            INFO("15 deg off back, side " << sign << ": classifier says " << classified
                 << ", machine activeSeq=" << r.activeSequence);
            CHECK(classified != dAttackDirection::kForwardSequenceId);
            CHECK(r.activeSequence == kHadoukenSequenceSentinel);
            CHECK(r.spawned);
        }
        {
            FAttackRig rig;
            rig.holdStickOffBack(sign * outside);
            const unsigned int classified =
                dAttackDirection::classify(rig.aim, rig.moveWorld, rig.moveStick);
            const TickRecord r = rig.tick(false, true);
            INFO("30 deg off back, side " << sign << ": classifier says " << classified
                 << ", machine activeSeq=" << r.activeSequence);
            CHECK(r.state == DAttackState::Attacking);
            CHECK(r.activeSequence == classified);
            CHECK_FALSE(r.spawned);
        }
    }
}

TEST_CASE("DAttack.AttackTransitions.FirstSwingAfterProjectileIsNormal", "[DAttack][AttackTransitions]")
{
    using namespace attackTransitionTests;

    struct Buttons { bool attackLeft; bool attackRight; };
    const Buttons buttonRows[] = { { true, false }, { false, true } };
    const unsigned int sides[] = { dAttackDirection::kRightSequenceId, dAttackDirection::kLeftSequenceId };

    for (const Buttons& buttons : buttonRows)
    {
        for (const unsigned int side : sides)
        {
            FAttackRig rig;
            const std::uint32_t idleTick = fireAndSettle(rig);
            REQUIRE(rig.history[idleTick - 1u].state == DAttackState::Idle);
            REQUIRE(rig.spawnedTicks() == std::vector<std::uint32_t>{ 1u });

            rig.holdStick(sideAngle(side));
            REQUIRE(classified(rig) == side);
            rig.run(kSwingRunTicks, buttons.attackLeft, buttons.attackRight);

            const std::vector<unsigned int> swings = rig.swingSequences();
            INFO("side " << side << " L=" << buttons.attackLeft << " R=" << buttons.attackRight << " swings "
                 << Catch::StringMaker<std::vector<unsigned int>>::convert(swings) << "\n" << rig.trace());
            REQUIRE(swings.size() >= 2u);
            CHECK(swings[0] == side);
            CHECK(swings[1] == authoredFollowUpOf(side));
        }
    }
}

TEST_CASE("DAttack.AttackTransitions.ProjectileInputMidSwingIsNotAFollowUp", "[DAttack][AttackTransitions]")
{
    using namespace attackTransitionTests;

    FAttackRig rig;

    float leftOfBack = degrees(15.f);
    rig.holdStickOffBack(leftOfBack);
    if (classified(rig) != dAttackDirection::kLeftSequenceId)
        leftOfBack = -leftOfBack;
    rig.holdStickOffBack(leftOfBack);
    REQUIRE(classified(rig) == dAttackDirection::kLeftSequenceId);
    REQUIRE(dAttackMachineSimulation::wantsHeldProjectile(dAttackMachineSimulation::PlayerInputView{
        .aimDirection = rig.aim, .attackLeft = false, .attackRight = true,
        .moveDirection = rig.moveStick, .moveDirectionWorld = rig.moveWorld }));

    rig.holdStick(kLeftOfAim);
    const TickRecord start = rig.tick(true, false);
    REQUIRE(start.activeSequence == dAttackDirection::kLeftSequenceId);

    const std::uint32_t pastFollowUpWindow =
        1u + dAttackMachineSimulation::swingTickCount(kFollowUpWindowSeconds, rig.dt) + 6u;
    REQUIRE(pastFollowUpWindow + 4u < start.attackEndTick);
    while (rig.nextTick < pastFollowUpWindow)
        rig.tick(false, false);
    REQUIRE(rig.radial().attackTimer > 0.3f);

    rig.holdStickOffBack(leftOfBack);
    while (rig.nextTick <= start.attackEndTick + 3u)
        rig.tick(false, true);

    INFO("swing end tick " << start.attackEndTick << "\n" << rig.trace());
    CHECK(rig.queuedSequences().empty());
    CHECK(rig.swingSequences() == std::vector<unsigned int>{ dAttackDirection::kLeftSequenceId });
    CHECK(rig.history[start.attackEndTick - 1u].state == DAttackState::Idle);
    REQUIRE_FALSE(rig.firedTicks().empty());
    CHECK(rig.firedTicks().front() == start.attackEndTick + 1u);
    CHECK(rig.spawnedTicks().front() == start.attackEndTick + 1u);
}

TEST_CASE("DAttack.AttackTransitions.FollowUpPressIsTheClassifiedSideWithoutProjectileIntent", "[DAttack][AttackTransitions]")
{
    using namespace attackTransitionTests;
    using dAttackMachineSimulation::PlayerInputView;
    using dAttackMachineSimulation::followUpPressSequence;
    using dAttackMachineSimulation::followUpSequenceFor;
    using dAttackMachineSimulation::wantsProjectile;

    CHECK(dAttackMachineSimulation::kRightFollowUpSequenceId == kAuthoredRightFollowUp);
    CHECK(dAttackMachineSimulation::kLeftFollowUpSequenceId == kAuthoredLeftFollowUp);
    CHECK(followUpSequenceFor(kHadoukenSequenceSentinel, dAttackDirection::kLeftSequenceId) == InvalidAttackSequenceId);
    CHECK(followUpSequenceFor(kHadoukenSequenceSentinel, dAttackDirection::kRightSequenceId) == InvalidAttackSequenceId);

    const glm::vec3 aim = glm::normalize(glm::vec3(-0.8f, -0.3f, -0.6f));
    auto view = [&](float aimRelativeAngle, bool attackLeft, bool attackRight, std::uint32_t action = 0u) {
        const glm::vec3 stick = stickAt(aim, aimRelativeAngle);
        return PlayerInputView{ .aimDirection = aim, .attackLeft = attackLeft, .attackRight = attackRight,
                                .moveDirection = simFrame::forwardRight(stick), .moveDirectionWorld = stick,
                                .triggeredActionId = action };
    };

    std::size_t projectileRows = 0u;
    std::size_t sideRows = 0u;
    for (int d = 0; d < 360; ++d)
    {
        const float a = degrees(static_cast<float>(d));
        const PlayerInputView neither = view(a, false, false);
        const PlayerInputView attack1 = view(a, true, false);
        const PlayerInputView attack2 = view(a, false, true);
        const unsigned int side = dAttackDirection::classify(attack1.aimDirection, attack1.moveDirectionWorld,
                                                             attack1.moveDirection);
        INFO("aim-relative angle " << d << " deg, classifier " << side);

        CHECK(followUpPressSequence(neither, wantsProjectile(neither)) == InvalidAttackSequenceId);
        CHECK(followUpPressSequence(attack1, wantsProjectile(attack1)) == side);
        CHECK(followUpPressSequence(view(a, true, false, inputSequence::kHadoukenActionId),
                                    wantsProjectile(view(a, true, false, inputSequence::kHadoukenActionId)))
              == InvalidAttackSequenceId);

        if (dAttackMachineSimulation::wantsHeldProjectile(attack2))
        {
            ++projectileRows;
            sideRows += side != dAttackDirection::kForwardSequenceId ? 1u : 0u;
            CHECK(followUpPressSequence(attack2, wantsProjectile(attack2)) == InvalidAttackSequenceId);
            CHECK(followUpPressSequence(view(a, true, true), wantsProjectile(view(a, true, true))) == InvalidAttackSequenceId);
        }
        else
        {
            CHECK(followUpPressSequence(attack2, wantsProjectile(attack2)) == side);
            CHECK(followUpPressSequence(view(a, true, true), wantsProjectile(view(a, true, true))) == side);
        }
    }
    CHECK(projectileRows > 0u);
    CHECK(sideRows > 0u);
}

TEST_CASE("DAttack.AttackTransitions.DualPressOnAGuardBlockTickQueuesNothing", "[DAttack][AttackTransitions]")
{
    using namespace attackTransitionTests;

    for (const bool insideRestartWindow : { true, false })
    {
        FAttackRig rig;
        rig.holdStick(kRightOfAim);
        const TickRecord start = rig.tick(true, false);
        REQUIRE(start.activeSequence == dAttackDirection::kRightSequenceId);

        const std::uint32_t blockTick = insideRestartWindow ? 3u : 25u;
        while (rig.nextTick < blockTick)
            rig.tick(false, false);
        if (insideRestartWindow)
            REQUIRE(rig.radial().attackTimer < 0.1f);
        else
            REQUIRE(rig.radial().attackTimer > 0.3f);

        rig.character.editAllState().editDerivedState()
            .edit<brawlerHitRouting::derivedState::InboundHit>().wasGuardBlockedThisTick = true;
        const TickRecord blocked = rig.tick(true, true);

        INFO((insideRestartWindow ? "block inside the 0.1 s restart window" : "block past 0.3 s") << "\n" << rig.trace());
        CHECK(blocked.state == DAttackState::GuardFlinch);
        CHECK(blocked.activeSequence == InvalidAttackSequenceId);
        CHECK(blocked.queuedSequence == InvalidAttackSequenceId);

        rig.run(2u * rig.commitmentTicks(), false, false);
        REQUIRE(rig.history.back().state == DAttackState::Idle);
        CHECK(rig.history.back().queuedSequence == InvalidAttackSequenceId);

        rig.history.clear();
        rig.run(kSwingRunTicks, true, false);
        const std::vector<unsigned int> swings = rig.swingSequences();
        INFO("swings after the recoil " << Catch::StringMaker<std::vector<unsigned int>>::convert(swings));
        REQUIRE(swings.size() >= 2u);
        CHECK(swings[0] == dAttackDirection::kRightSequenceId);
        CHECK(swings[1] == kAuthoredRightFollowUp);
    }
}

TEST_CASE("DAttack.AttackTransitions.CommitmentLeavesThePunishWindow", "[DAttack][AttackTransitions]")
{
    using namespace attackTransitionTests;
    constexpr std::uint32_t kAssumedInputDelayTicks   = 6u;
    constexpr std::uint32_t kPunishReactionTicks      = 10u;
    constexpr std::uint32_t kMaxPunishableFlightTicks = 5u;

    const simulatableBrawler::StaticData staticData;
    auto ticksToTheAimSegment = [&staticData](unsigned int sequenceId, float dt) {
        const DAttackRadialSequence& sequence = staticData.m_attackSequences[sequenceId];
        const DAttackSegment aimSegment = sequence.getAttackSegment(0.f);
        INFO("sequence " << sequenceId << " aim segment " << aimSegment.index);
        REQUIRE(aimSegment.index + 1u < sequence.getAttackPointCount());
        REQUIRE(aimSegment.state == DAttackRadialSequenceState::Damaging);
        return dAttackMachineSimulation::swingTickCount(sequence.getAttackPointTime(aimSegment.index), dt);
    };

    for (const float dt : { 1.f / 60.f, 0.016667f })
    {
        const std::uint32_t rightK   = ticksToTheAimSegment(dAttackDirection::kRightSequenceId, dt);
        const std::uint32_t leftK    = ticksToTheAimSegment(dAttackDirection::kLeftSequenceId, dt);
        const std::uint32_t forwardK = ticksToTheAimSegment(dAttackDirection::kForwardSequenceId, dt);
        const std::uint32_t slowestK = std::max({ rightK, leftK, forwardK });
        const std::uint32_t required =
            slowestK + kAssumedInputDelayTicks + kPunishReactionTicks + kMaxPunishableFlightTicks;
        const std::uint32_t commitment = dAttackMachineSimulation::swingTickCount(kHadoukenCommitmentSeconds, dt);
        INFO("dt=" << dt << " side k=" << rightK << "/" << leftK << " forward k=" << forwardK
             << " required=" << required << " commitment=" << commitment);
        CHECK(commitment >= required);
    }
}

#endif
