// SPDX-License-Identifier: BUSL-1.1
// docs/StartPrecedenceTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/Attacks/Radial/DAttackDirectionClassifier.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/BrawlerCharacterBindings.h"
#include "OGBrawler/BrawlerGroundFrame.h"
#include "OGBrawler/OGBrawlerLog.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGSimulation/BodyId.h"
#include "OGSimulation/SimulationDependencies.h"
#include "OGSimulation/SimulationFrame.h"

#include "../../BrawlerSimulationMocks.h"

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace
{
namespace startPrecedence
{

using Phys = brawlerTestMocks::MockPhysicsAdapter;

inline constexpr float kDt = 1.f / 60.f;
inline constexpr std::uint32_t kTick = 100u;

using Composite = SimulationStateComposite<
    dAttackRadialSimulation::InitialConditions,
    dAttackRadialSimulation::State,
    dAttackMachineSimulation::State,
    brawlerProjectileSimulation::InitialConditions,
    brawlerProjectileSimulation::State>;

struct Rig
{
    simulatableBrawler::StaticData staticData;
    Phys phys;
    Composite state;
    simulatableBrawler::CharacterBindings characterBindings{ BodyId{ 1 } };
    brawlerHitRouting::derivedState::InboundHit inbound;
    brawlerGround::GroundSample ground;
    std::vector<std::string> logLines;
    std::function<void(const char*)> previousSink;

    Rig()
        : previousSink(::ogblog::g_sink)
    {
        ::ogblog::setGlobal([this](const char* line) { logLines.emplace_back(line); });
    }

    ~Rig()
    {
        ::ogblog::setGlobal(std::move(previousSink));
    }

    Rig(const Rig&) = delete;
    Rig& operator=(const Rig&) = delete;

    dAttackMachineSimulation::State& machine() { return state.edit<dAttackMachineSimulation::State>(); }
    dAttackRadialSimulation::State& radial() { return state.edit<dAttackRadialSimulation::State>(); }
    dAttackRadialSimulation::InitialConditions& radialIc() { return state.edit<dAttackRadialSimulation::InitialConditions>(); }
    brawlerProjectileSimulation::InitialConditions& projectileIc()
    {
        return state.edit<brawlerProjectileSimulation::InitialConditions>();
    }

    void step(const dAttackMachineSimulation::PlayerInputView& view)
    {
        namespace machine = dAttackMachineSimulation;
        const machine::IntegrationUtils<Phys> utils(kDt, kTick, staticData.m_attackSequences, phys,
            staticData.m_projectileStaticData);
        SimulationComposite<brawlerGround::GroundSample, brawlerHitRouting::derivedState::InboundHit> derived(ground, inbound);
        auto deps = makeDependencies<machine::Dependencies>(state, derived);
        machine::integrate3(kDt, machine::AllInput<Phys>(view, utils), deps, characterBindings);
    }

    bool logged(const char* fragment) const
    {
        for (const std::string& line : logLines)
            if (line.find(fragment) != std::string::npos)
                return true;
        return false;
    }
};

// Right button down, stick pulled straight back from the aim, no motion matched this tick.
dAttackMachineSimulation::PlayerInputView heldProjectilePress()
{
    dAttackMachineSimulation::PlayerInputView view{};
    view.aimDirection = simFrame::kForward;
    view.attackLeft = false;
    view.attackRight = true;
    view.moveDirectionWorld = -simFrame::kForward;
    view.moveDirection = glm::vec2(0.f, -1.f);
    view.triggeredActionId = 0u;
    return view;
}

} // namespace startPrecedence
} // namespace

TEST_CASE("DAttack.StartPrecedence.HeldProjectilePressAtIdleLaunchesAndDoesNotSwing", "[DAttack][StartPrecedence]")
{
    using namespace startPrecedence;
    Rig rig;
    const dAttackMachineSimulation::PlayerInputView press = heldProjectilePress();

    // One press, two claimants: the projectile's held trigger and a radial swing both accept it.
    REQUIRE(dAttackMachineSimulation::wantsHeldProjectile(press));
    REQUIRE((press.attackLeft || press.attackRight));
    const unsigned int swingThePressWouldStart = dAttackDirection::classify(
        press.aimDirection, glm::vec3(press.moveDirectionWorld), glm::vec2(press.moveDirection));
    REQUIRE(swingThePressWouldStart != InvalidAttackSequenceId);

    REQUIRE(rig.machine().m_currentState == DAttackState::Idle);
    REQUIRE(rig.projectileIc().spawnRequestPending == 0);

    rig.step(press);

    const dAttackMachineSimulation::State& machine = rig.machine();
    CHECK(machine.m_currentState == DAttackState::Attacking);
    CHECK(machine.m_activeAttackSequence == kHadoukenSequenceSentinel);
    CHECK(machine.m_activeAttackSequence != swingThePressWouldStart);
    CHECK(rig.projectileIc().spawnRequestPending == 1);
    CHECK(rig.radialIc().activeAttackSequence == kHadoukenSequenceSentinel);
    CHECK(rig.radialIc().activeAttackSequence == machine.m_activeAttackSequence);
    CHECK(rig.logged("Idle -> Attacking (Hadouken"));
    CHECK_FALSE(rig.logged("Idle -> Attacking seq="));
}

TEST_CASE("DAttack.StartPrecedence.GuardBlockWhileTheRadialIsIdleFallsThroughToIdle", "[DAttack][StartPrecedence]")
{
    using namespace startPrecedence;
    Rig rig;

    rig.machine().m_currentState = DAttackState::Attacking;
    rig.machine().m_timeInCurrentState = 0.5f;
    rig.machine().m_activeAttackSequence = 0u;
    rig.radialIc().activeAttackSequence = 0u;
    rig.radial().currenSequenceId = InvalidAttackSequenceId;
    rig.radial().attackTimer = 0.f;
    rig.inbound.wasGuardBlockedThisTick = true;

    rig.step(dAttackMachineSimulation::PlayerInputView{});

    const dAttackMachineSimulation::State& machine = rig.machine();
    CHECK(rig.logged("Attacking -> GuardFlinch (guard blocked)"));
    CHECK(rig.logged("Attacking -> Idle (radial finished, no queued)"));
    CHECK(machine.m_currentState == DAttackState::Idle);
    CHECK(machine.m_timeInCurrentState == 0.f);
    CHECK(machine.m_activeAttackSequence == InvalidAttackSequenceId);
    CHECK(machine.m_queuedAttackSequence == InvalidAttackSequenceId);
    CHECK(rig.radialIc().activeAttackSequence == InvalidAttackSequenceId);
}

#endif // WITH_LOW_LEVEL_TESTS
