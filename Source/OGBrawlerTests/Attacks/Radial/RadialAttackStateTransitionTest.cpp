// SPDX-License-Identifier: BUSL-1.1
// docs/RadialAttackStateTransitionTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "../../BrawlerTestInputs.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attacks/Radial/RadialAttackIds.h"
#include "OGBrawler/Attack/AttackId.h"
#include "OGBrawler/Attacks/Radial/DAttackDirectionClassifier.h"
#include "OGBrawler/Attack/BrawlerInboundHit.h"
#include "OGBrawler/Attack/BrawlerHitRoutingSystem.h"
#include "OGBrawler/Attack/HitTargets.h"
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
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

    StorageView<SimulatableBrawler> view()
    {
        return storage.projectTo<SimulatableList<SimulatableBrawler>>();
    }

    const dAttackMachineSimulation::State& machine() const
    {
        return character.getAllState().getState().get<dAttackMachineSimulation::State>();
    }

    const dAttackRadialSimulation::State& radial() const
    {
        return character.getAllState().getState().get<dAttackRadialSimulation::State>();
    }

    void holdStick(float aimRelativeAngle)
    {
        moveWorld = stickAt(aim, aimRelativeAngle);
        moveStick = simFrame::forwardRight(moveWorld);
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

        simulatableBrawler::PlayerInput input = brawlerTestInputs::make({
            .aimDirection       = aim,
            .attackLeft         = attackLeft,
            .attackRight        = attackRight,
            .moveStick          = moveStick,
            .moveDirectionWorld = moveWorld,
            .triggeredActionId  = triggeredActionId });
        const SimulationTimeStep step(t, false, false, false, dt);
        character.integrate(step, input, physAdapter, queryAdapter, staticData);
        character.editAllState().editDerivedState()
            .edit<brawlerInboundHit::DerivedState>() = brawlerInboundHit::DerivedState{};

        TickRecord record;
        record.tick           = t;
        record.state          = machine().m_currentState;
        record.activeSequence = machine().m_activeAttackSequence;
        record.queuedSequence = machine().m_queuedAttackSequence;
        record.attackEndTick  = machine().m_attackEndTick;
        record.fired          = record.state == DAttackState::Attacking
                                && record.activeSequence == brawlerRadial::kOtherAttackStarted
                                && machine().m_timeInCurrentState == 0.f;

        history.push_back(record);
        return record;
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
                  + "/" + (r.activeSequence == brawlerRadial::kOtherAttackStarted ? std::string("O")
                           : r.activeSequence == InvalidAttackSequenceId ? std::string("-")
                           : std::to_string(r.activeSequence))
                  + (r.queuedSequence != InvalidAttackSequenceId ? "q" + std::to_string(r.queuedSequence) : std::string())
                  + " ";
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

} // namespace
} // namespace attackTransitionTests

TEST_CASE("DAttack.AttackTransitions.LeftSwingFollowUpWithAttack1", "[DAttack][AttackTransitions]")
{
    using namespace attackTransitionTests;

    FAttackRig rig;
    rig.holdStick(kLeftOfAim);
    REQUIRE(classified(rig) == dAttackDirection::kLeftSequenceId);

    rig.run(kSwingRunTicks, true, false);

    const std::vector<unsigned int> swings = rig.swingSequences();
    INFO("swings " << Catch::StringMaker<std::vector<unsigned int>>::convert(swings) << "\n" << rig.trace());
    REQUIRE(swings.size() >= 3u);
    CHECK(swings[0] == dAttackDirection::kLeftSequenceId);
    CHECK(swings[1] == kAuthoredLeftFollowUp);
    CHECK(swings[2] == kAuthoredLeftFollowUp);
    CHECK(rig.logLinesContaining("[Machine.transition] Attacking -> Attacking (queued seq=3)") >= 2u);
}

TEST_CASE("DAttack.AttackTransitions.RightSwingFollowUpWithAttack2", "[DAttack][AttackTransitions]")
{
    using namespace attackTransitionTests;

    FAttackRig rig;
    rig.holdStick(kRightOfAim);
    REQUIRE(classified(rig) == dAttackDirection::kRightSequenceId);

    rig.run(kSwingRunTicks, false, true);

    const std::vector<unsigned int> swings = rig.swingSequences();
    INFO("swings " << Catch::StringMaker<std::vector<unsigned int>>::convert(swings) << "\n" << rig.trace());
    REQUIRE(swings.size() >= 3u);
    CHECK(swings[0] == dAttackDirection::kRightSequenceId);
    CHECK(swings[1] == kAuthoredRightFollowUp);
    CHECK(swings[2] == kAuthoredRightFollowUp);
    CHECK(rig.firedTicks().empty());
}

TEST_CASE("DAttack.AttackTransitions.PreviouslyWorkingFollowUpsStillChain", "[DAttack][AttackTransitions]")
{
    using namespace attackTransitionTests;

    struct Row { unsigned int side; bool attackLeft; bool attackRight; };
    const Row rows[] = {
        { dAttackDirection::kRightSequenceId, true,  false },
        { dAttackDirection::kLeftSequenceId,  false, true  },
    };

    for (const Row& row : rows)
    {
        FAttackRig rig;
        rig.holdStick(sideAngle(row.side));
        REQUIRE(classified(rig) == row.side);

        rig.run(kSwingRunTicks, row.attackLeft, row.attackRight);

        const std::vector<unsigned int> swings = rig.swingSequences();
        INFO("side " << row.side << " L=" << row.attackLeft << " R=" << row.attackRight << " swings "
             << Catch::StringMaker<std::vector<unsigned int>>::convert(swings) << "\n" << rig.trace());
        REQUIRE(swings.size() >= 3u);
        CHECK(swings[0] == row.side);
        CHECK(swings[1] == authoredFollowUpOf(row.side));
        CHECK(swings[2] == authoredFollowUpOf(row.side));
    }
}

TEST_CASE("DAttack.AttackTransitions.OppositeOrForwardPressIsNotAFollowUp", "[DAttack][AttackTransitions]")
{
    using namespace attackTransitionTests;

    struct Buttons { bool attackLeft; bool attackRight; };
    const Buttons buttonRows[] = { { true, false }, { false, true } };
    const unsigned int sides[] = { dAttackDirection::kRightSequenceId, dAttackDirection::kLeftSequenceId };

    for (const Buttons& buttons : buttonRows)
    {
        for (const unsigned int side : sides)
        {
            const unsigned int opposite = side == dAttackDirection::kRightSequenceId
                ? dAttackDirection::kLeftSequenceId : dAttackDirection::kRightSequenceId;

            struct Then { const char* name; bool neutral; float angle; unsigned int expectedNext; };
            const Then thens[] = {
                { "opposite side", false, sideAngle(opposite), opposite },
                { "forward",       false, 0.f,                 dAttackDirection::kForwardSequenceId },
                { "neutral stick", true,  0.f,                 dAttackDirection::kForwardSequenceId },
            };

            for (const Then& then : thens)
            {
                FAttackRig rig;
                rig.holdStick(sideAngle(side));
                const TickRecord start = rig.tick(buttons.attackLeft, buttons.attackRight);
                REQUIRE(start.activeSequence == side);

                if (then.neutral)
                    rig.releaseStick();
                else
                    rig.holdStick(then.angle);
                REQUIRE(classified(rig) == then.expectedNext);

                while (rig.nextTick <= start.attackEndTick + 2u)
                    rig.tick(buttons.attackLeft, buttons.attackRight);

                const std::vector<unsigned int> swings = rig.swingSequences();
                INFO("start side " << side << ", then " << then.name << ", L=" << buttons.attackLeft
                     << " R=" << buttons.attackRight << " swings "
                     << Catch::StringMaker<std::vector<unsigned int>>::convert(swings) << "\n" << rig.trace());
                CHECK(rig.queuedSequences().empty());
                CHECK(rig.history[start.attackEndTick - 1u].state == DAttackState::Idle);
                REQUIRE(swings.size() == 2u);
                CHECK(swings[0] == side);
                CHECK(swings[1] == then.expectedNext);
            }
        }
    }
}

TEST_CASE("DAttack.AttackTransitions.MeleeGuardBlockRecoilIsUnchanged", "[DAttack][AttackTransitions]")
{
    using namespace attackTransitionTests;
    constexpr std::uint32_t kMeleeGuardBlockRecoilTicks = 18u;

    for (const float dt : { 1.f / 60.f, 0.016667f })
    {
        FAttackRig rig;
        rig.dt = dt;
        rig.holdStick(kRightOfAim);
        REQUIRE(rig.tick(true, false).activeSequence == dAttackDirection::kRightSequenceId);
        rig.releaseStick();
        while (rig.nextTick < 10u)
            rig.tick(false, false);

        rig.character.editAllState().editDerivedState()
            .edit<brawlerInboundHit::DerivedState>().wasGuardBlockedThisTick = true;
        const TickRecord blocked = rig.tick(false, false);
        REQUIRE(blocked.state == DAttackState::GuardFlinch);
        while (rig.nextTick <= blocked.tick + 2u * kMeleeGuardBlockRecoilTicks
               && rig.history.back().state == DAttackState::GuardFlinch)
            rig.tick(false, false);

        INFO("dt=" << dt << "\n" << rig.trace());
        CHECK(rig.history.back().state == DAttackState::Idle);
        CHECK(rig.history.back().tick - blocked.tick == kMeleeGuardBlockRecoilTicks);
    }
}

#endif
