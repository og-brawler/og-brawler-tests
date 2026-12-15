// SPDX-License-Identifier: BUSL-1.1
// docs/SubSimulationIntegrateTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "JournalingAdapter.h"
#include "../BrawlerSimulationMocks.h"

#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGBrawler/Character/TickContext.h"
#include "OGBrawler/Attack/BrawlerInboundHit.h"
#include "OGBrawler/Attack/HitEvent.h"
#include "OGBrawler/Guard/GuardSeam.h"
#include "OGBrawler/Movement/MovementQueries.h"
#include "OGSimulation/BodyId.h"
#include "OGSimulation/QueryGeometry.h"
#include "OGSimulation/SimulationComposite.h"
#include "OGSimulation/SimulationDependencies.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SimulationTimeContext.h"
#include "OGSimulation/SubSimulationList.h"

#include "glm/gtc/matrix_transform.hpp"

#include <bit>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
namespace subSimulationIntegrate
{

using Phys = brawlerTestMocks::MockPhysicsAdapter;
using Query = brawlerTestMocks::MockSpatialQueryAdapter;
using JPhys = callJournal::JournalingPhysicsAdapter<Phys>;
using JQuery = callJournal::JournalingQueryAdapter<Query>;
using Bodies = std::remove_cvref_t<decltype(std::declval<const SimulatableBrawler&>().getPhysicsComposite())>;
using Context = brawlerCharacter::TickContext<JPhys, JQuery, simulatableBrawler::StaticData, Bodies>;

inline constexpr float kDt = 1.f / 60.f;
inline constexpr std::uint32_t kTick = 120u;

inline constexpr BodyId kCapsule{ 0u };
inline constexpr BodyId kWeapon{ 1u };
inline constexpr BodyId kGuard{ 2u };
inline constexpr BodyId kProjectile0{ 3u };
inline constexpr BodyId kProjectile1{ 4u };
inline constexpr BodyId kProjectile2{ 5u };

static_assert(std::is_same_v<simulatableBrawler::DerivedState,
                  SimulationDerivedComposite<dAttackRadialSimulation::DerivedState, dAttackGuardSimulation::DerivedState,
                      brawlerProjectileSimulation::DerivedState, brawlerMovementSimulation::DerivedState,
                      brawlerInboundHit::DerivedState, brawlerRingout::DerivedState, brawlerAttack::ReportedHits,
                      brawlerGround::GroundSample, brawlerPulse::DerivedState>>,
    "derivedWordsOf below compares these nine derived slices field by field: a slice added to "
    "simulatableBrawler::DerivedState must be added to it, or the equivalence cases stop comparing it");

Bodies makeBodies()
{
    Bodies bodies;
    auto& weapon = bodies.edit<dAttackRadialSimulation::PhysicsDeclaration>().bindings;
    weapon.ownBodyId = kWeapon;
    weapon.parentBodyId = kCapsule;
    weapon.attachmentOffset = simFrame::kUp * 0.3f;
    auto& guard = bodies.edit<dAttackGuardSimulation::PhysicsDeclaration>().bindings;
    guard.ownBodyId = kGuard;
    guard.parentBodyId = kCapsule;
    guard.attachmentOffset = simFrame::kUp * 0.3f;
    guard.shapeIds = { ShapeId{ 8u } };
    bodies.edit<brawlerProjectileSimulation::PhysicsDeclaration<0>>().bindings.ownBodyId = kProjectile0;
    bodies.edit<brawlerProjectileSimulation::PhysicsDeclaration<1>>().bindings.ownBodyId = kProjectile1;
    bodies.edit<brawlerProjectileSimulation::PhysicsDeclaration<2>>().bindings.ownBodyId = kProjectile2;
    auto& capsule = bodies.edit<brawlerMovementSimulation::PhysicsDeclaration>().bindings;
    capsule.ownBodyId = kCapsule;
    capsule.queryVolumeIds = { QueryVolumeId{ 6u }, QueryVolumeId{ 7u } };
    return bodies;
}

void placeBodies(Phys& phys)
{
    phys.bodies[kCapsule.value].transform = glm::translate(glm::mat4(1.f), glm::vec3(1.25f, -0.5f, 2.f));
    phys.bodies[kWeapon.value].transform = glm::translate(glm::mat4(1.f), glm::vec3(1.f, 0.f, 2.5f));
    phys.bodies[kGuard.value].transform = glm::translate(glm::mat4(1.f), glm::vec3(1.5f, -0.25f, 2.25f));
}

// The read-only inputs both lanes of a case share.
struct World
{
    const simulatableBrawler::StaticData& staticData;
    const Bodies& bodies;
    simulatableBrawler::PlayerInput input{};
    simulatableBrawler::CharacterBindings characterBindings{ kCapsule };
    brawlerGround::GroundSample ground{};
    bool rooted = false;
};

// One lane: its own State, DerivedState, mock adapters and journal.
struct Lane
{
    simulatableBrawler::State state;
    simulatableBrawler::DerivedState derived;
    Phys phys{ 8u };
    Query query;
    callJournal::Journal journal;
    JPhys jphys{ phys, journal };
    JQuery jquery{ query, journal };

    Lane()
    {
        placeBodies(phys);
        journal.beginTick(kTick);
    }

    Lane(const Lane&) = delete;
    Lane& operator=(const Lane&) = delete;
};

Context contextOf(Lane& lane, const World& world)
{
    return Context{
        .state = lane.state,
        .input = world.input,
        .derived = lane.derived,
        .staticData = world.staticData,
        .bodies = world.bodies,
        .dt = kDt,
        .tick = kTick,
        .physics = lane.jphys,
        .query = lane.jquery,
        .characterBindings = world.characterBindings,
        .rooted = world.rooted };
}

template <typename SubSimT>
void throughContext(Lane& lane, const World& world)
{
    lane.derived.edit<brawlerGround::GroundSample>() = world.ground;
    Context context = contextOf(lane, world);
    integrateSubSimulation<SubSimT>(context);
}

// The direct calls: each is SimulatableBrawler::integrate's block for that sub-simulation as it stood before
// og-brawler-feature-separation task A22 (og-brawler 536f40e), with the lane's objects in place of the composite's.
void directMachine(Lane& lane, const World& world)
{
    dAttackMachineSimulation::IntegrationUtils<JPhys> machineUtils(kDt, kTick, world.staticData.m_attackSequences, lane.jphys,
        world.staticData.m_projectileStaticData);
    lane.derived.edit<brawlerGround::GroundSample>() = world.ground;
    auto deps = makeDependencies<dAttackMachineSimulation::Dependencies>(lane.state, lane.derived);
    const dAttackMachineSimulation::PlayerInputView machineInput = dAttackMachineSimulation::PlayerInputView::from(world.input);
    dAttackMachineSimulation::integrate3(kDt, dAttackMachineSimulation::AllInput<JPhys>(machineInput, machineUtils), deps,
        world.characterBindings);
}

void directGuard(Lane& lane, const World& world)
{
    dAttackGuardSimulation::IntegrationUtils<JPhys, JQuery> guardUtils(kDt, lane.jphys, lane.jquery);
    lane.derived.edit<brawlerGround::GroundSample>() = world.ground;
    auto deps = makeDependencies<dAttackGuardSimulation::Dependencies>(lane.state, lane.derived);
    const dAttackGuardSimulation::PlayerInputView guardInput = dAttackGuardSimulation::PlayerInputView::from(world.input);
    dAttackGuardSimulation::integrate(kDt, dAttackGuardSimulation::AllInput<JPhys, JQuery>(guardInput, guardUtils),
        world.staticData.m_guardSimulationStaticData, deps,
        world.bodies.get<dAttackGuardSimulation::PhysicsDeclaration>().bindings);
}

void directGround(Lane& lane, const World& world)
{
    lane.derived.edit<brawlerGround::GroundSample>() = world.ground;
    lane.derived.edit<brawlerGround::GroundSample>() = brawlerMovement::attackGroundOf(
        lane.state.get<brawlerMovementSimulation::State>(), world.staticData.m_movementStaticData,
        world.bodies.get<brawlerMovementSimulation::PhysicsDeclaration>().bindings, lane.jquery);
}

void directProjectile(Lane& lane, const World& world)
{
    lane.derived.edit<brawlerGround::GroundSample>() = world.ground;
    brawlerProjectileSimulation::IntegrationUtils<JPhys> projectileUtils(kDt, kTick, lane.jphys);
    auto deps = makeDependencies<brawlerProjectileSimulation::Dependencies>(lane.state, lane.derived);
    const brawlerProjectileSimulation::PlayerInputView projectileInput =
        brawlerProjectileSimulation::PlayerInputView::from(world.input);
    const std::array<brawlerProjectileSimulation::RuntimeBindings, brawlerProjectileSimulation::kMaxProjectilePoolSize>
        projectileBindings = { world.bodies.get<brawlerProjectileSimulation::PhysicsDeclaration<0>>().bindings,
            world.bodies.get<brawlerProjectileSimulation::PhysicsDeclaration<1>>().bindings,
            world.bodies.get<brawlerProjectileSimulation::PhysicsDeclaration<2>>().bindings };
    brawlerProjectileSimulation::integrate(kDt,
        brawlerProjectileSimulation::AllInput<JPhys>(projectileInput, projectileUtils),
        world.staticData.m_projectileStaticData, deps, projectileBindings);
}

void directRadial(Lane& lane, const World& world)
{
    lane.derived.edit<brawlerGround::GroundSample>() = world.ground;
    dAttackRadialSimulation::IntegrationUtils<JPhys> radialUtils(kDt, lane.jphys);
    auto deps = makeDependencies<dAttackRadialSimulation::Dependencies>(lane.state, lane.derived);
    const dAttackRadialSimulation::PlayerInputView radialInput = dAttackRadialSimulation::PlayerInputView::from(world.input);
    dAttackRadialSimulation::integrate(kDt, dAttackRadialSimulation::AllInput<JPhys>(radialInput, radialUtils),
        world.staticData.m_attackSimulationStaticData, deps,
        world.bodies.get<dAttackRadialSimulation::PhysicsDeclaration>().bindings);
}

void directRingout(Lane& lane, const World& world)
{
    lane.derived.edit<brawlerGround::GroundSample>() = world.ground;
    auto deps = makeDependencies<brawlerRingout::Dependencies>(lane.state, lane.derived);
    const brawlerRingout::PlayerInputView ringoutInput = brawlerRingout::PlayerInputView::from(world.input);
    const brawlerRingout::IntegrationUtils ringoutUtils(kTick);
    brawlerRingout::integrate(brawlerRingout::AllInput(ringoutInput, ringoutUtils), world.staticData.m_ringoutStaticData, deps);
}

void directMovement(Lane& lane, const World& world)
{
    lane.derived.edit<brawlerGround::GroundSample>() = world.ground;
    brawlerMovementSimulation::IntegrationUtils<JPhys, JQuery> movementUtils(kDt, kTick, lane.jphys, lane.jquery);
    auto deps = makeDependencies<brawlerMovementSimulation::Dependencies>(lane.state, lane.derived);
    const brawlerMovementSimulation::PlayerInputView movementInput = brawlerMovementSimulation::PlayerInputView::from(world.input);
    brawlerMovementSimulation::integrate(kDt,
        brawlerMovementSimulation::AllInput<JPhys, JQuery>(movementInput, movementUtils),
        world.staticData.m_movementStaticData, deps,
        world.bodies.get<brawlerMovementSimulation::PhysicsDeclaration>().bindings,
        world.rooted);
}

// ---- comparison ----------------------------------------------------------------------------------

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
};

std::vector<std::uint8_t> wireBytesOf(const simulatableBrawler::State& state)
{
    ByteSink sink;
    const std::uint32_t written = writeCompositeToSyncedBuffer(state, sink, 0u);
    sink.bytes.resize(written);
    return sink.bytes;
}

struct Words
{
    std::vector<std::uint32_t> words;

    void add(std::uint32_t word) { words.push_back(word); }
    void add(float value) { words.push_back(std::bit_cast<std::uint32_t>(value)); }
    void add(bool value) { words.push_back(value ? 1u : 0u); }
    void add(BodyId id) { words.push_back(id.value); }
    void add(const glm::vec2& value)
    {
        add(value.x);
        add(value.y);
    }
    void add(const glm::vec3& value)
    {
        add(value.x);
        add(value.y);
        add(value.z);
    }
};

std::vector<std::uint32_t> derivedWordsOf(const simulatableBrawler::DerivedState& derived)
{
    Words out;
    const auto& radial = derived.get<dAttackRadialSimulation::DerivedState>();
    for (const std::vector<dAttackRadialSimulation::DAttackHit>* hits : { &radial.getGuardHits(), &radial.getHitsThisTick() })
    {
        out.add(static_cast<std::uint32_t>(hits->size()));
        for (const dAttackRadialSimulation::DAttackHit& hit : *hits)
        {
            out.add(hit.position);
            out.add(hit.hitRootBodyId);
            out.add(hit.swingTangent);
            out.add(static_cast<std::uint32_t>(hit.targetId));
        }
    }
    out.add(radial.getGuardBlockedThisTick());

    static_assert(std::is_empty_v<dAttackGuardSimulation::DerivedState>, "the guard's derived slice holds nothing to compare");

    const auto& projectile = derived.get<brawlerProjectileSimulation::DerivedState>();
    for (const std::vector<brawlerProjectileSimulation::ProjectileIndicator>* list : { &projectile.hits, &projectile.blocks })
    {
        out.add(static_cast<std::uint32_t>(list->size()));
        for (const brawlerProjectileSimulation::ProjectileIndicator& entry : *list)
        {
            out.add(entry.position);
            out.add(entry.rootBodyId);
            out.add(entry.tickStamp);
        }
    }
    for (const brawlerProjectileSimulation::SlotDetection& slot : projectile.detectedThisTick)
    {
        out.add(static_cast<std::uint32_t>(slot.outcome));
        out.add(slot.struckRootBodyId);
        out.add(slot.objectPosition);
        out.add(slot.targetRootPosition);
        out.add(slot.guardUp);
    }

    const auto& movement = derived.get<brawlerMovementSimulation::DerivedState>();
    out.add(movement.surfaceNormal);
    out.add(movement.contactNormal);
    out.add(movement.lastProbePoint);
    out.add(movement.lastPushOut);
    out.add(static_cast<std::uint32_t>(movement.lastSupportState));

    const auto& inbound = derived.get<brawlerInboundHit::DerivedState>();
    out.add(inbound.wasHitThisTick);
    out.add(inbound.wasGuardBlockedThisTick);
    out.add(static_cast<std::uint32_t>(inbound.reactionKind));
    out.add(inbound.knockbackSpeed);
    out.add(inbound.flinchDuration);
    out.add(inbound.hitDirectionXY);
    out.add(inbound.hitDirectionWorld);

    out.add(derived.get<brawlerRingout::DerivedState>().diedThisTick);

    const auto& reported = derived.get<brawlerAttack::ReportedHits>();
    out.add(static_cast<std::uint32_t>(reported.events.size()));
    for (const brawlerAttack::HitEvent& event : reported.events)
    {
        out.add(event.targetRootBodyId);
        out.add(static_cast<std::uint32_t>(event.spec.kind));
        out.add(event.spec.knockbackSpeed);
        out.add(event.spec.lockoutDuration);
        out.add(static_cast<std::uint32_t>(event.spec.sameTickPrecedence));
        out.add(event.directionXY);
        out.add(event.directionWorld);
        out.add(event.attackId);
    }
    out.add(reported.attackerGuardBlocked);

    out.add(derived.get<brawlerGround::GroundSample>().normal);
    out.add(derived.get<brawlerPulse::DerivedState>().firedThisTick);
    return out.words;
}

std::vector<std::string> journalLines(const callJournal::Journal& journal)
{
    std::vector<std::string> lines;
    for (const callJournal::Entry& entry : journal.entries())
        lines.push_back(journal.describe(entry));
    return lines;
}

// The equivalence: the same journal (every adapter call, in order, with its arguments, bit for bit), the same State
// wire bytes and the same DerivedState, field by field.
void requireSameTick(const callJournal::Journal& viaContextJournal, const simulatableBrawler::State& viaContextState,
    const simulatableBrawler::DerivedState& viaContextDerived, const callJournal::Journal& directJournal,
    const simulatableBrawler::State& directState, const simulatableBrawler::DerivedState& directDerived)
{
    const std::vector<std::string> viaContext = journalLines(viaContextJournal);
    const std::vector<std::string> direct = journalLines(directJournal);
    CHECK(viaContext.size() == direct.size());
    for (std::size_t index = 0; index < viaContext.size() && index < direct.size(); ++index)
    {
        INFO("journal entry " << index);
        CHECK(viaContext[index] == direct[index]);
    }
    CHECK(wireBytesOf(viaContextState) == wireBytesOf(directState));
    CHECK(derivedWordsOf(viaContextDerived) == derivedWordsOf(directDerived));
}

void requireSameTick(const Lane& viaContext, const Lane& direct)
{
    requireSameTick(viaContext.journal, viaContext.state, viaContext.derived, direct.journal, direct.state, direct.derived);
}

std::size_t entriesOnBody(const callJournal::Journal& journal, BodyId body)
{
    std::size_t count = 0;
    for (const callJournal::Entry& entry : journal.entries())
        if (entry.body == body.value)
            ++count;
    return count;
}

simulatableBrawler::PlayerInput swingPress()
{
    simulatableBrawler::PlayerInput input{};
    input.aimDirection = simFrame::kForward;
    input.attackLeft = true;
    return input;
}

// Right button down, stick pulled straight back from the aim: the held Hadouken trigger
// (StartPrecedenceTest.cpp's heldProjectilePress, as a synced input).
simulatableBrawler::PlayerInput hadoukenPress()
{
    simulatableBrawler::PlayerInput input{};
    input.aimDirection = simFrame::kForward;
    input.attackRight = true;
    input.moveDirectionWorld = -simFrame::kForward;
    input.moveStick = glm::vec2(0.f, -1.f);
    return input;
}

simulatableBrawler::PlayerInput walkForward(std::uint8_t flags)
{
    simulatableBrawler::PlayerInput input{};
    input.aimDirection = simFrame::kForward;
    input.moveDirectionWorld = simFrame::kForward;
    input.moveStick = glm::vec2(0.f, 1.f);
    input.flags = flags;
    return input;
}

SweepHit tiltedFloor()
{
    SweepHit hit{};
    hit.blocked = true;
    hit.fraction = 0.5f;
    hit.normal = glm::normalize(simFrame::kUp + 0.25f * simFrame::kForward);
    hit.impactPoint = glm::vec3(1.25f, -1.f, 2.f);
    hit.surfaceNormal = hit.normal;
    return hit;
}

} // namespace subSimulationIntegrate
} // namespace

using namespace subSimulationIntegrate;

TEST_CASE("Character.SubSimulationIntegrate.MachineFromIdleEqualsTheDirectCall", "[SimulatableBrawler][SubSimulationIntegrate]")
{
    const simulatableBrawler::StaticData staticData;
    const Bodies bodies = makeBodies();
    World world{ staticData, bodies };
    world.input = swingPress();
    Lane viaContext;
    Lane direct;
    REQUIRE(viaContext.state.get<dAttackMachineSimulation::State>().m_currentState == DAttackState::Idle);

    throughContext<dAttackMachineSimulation::SubSimulation>(viaContext, world);
    directMachine(direct, world);

    CHECK(viaContext.state.get<dAttackMachineSimulation::State>().m_currentState == DAttackState::Attacking);
    requireSameTick(viaContext, direct);
}

TEST_CASE("Character.SubSimulationIntegrate.MachineHadoukenEqualsTheDirectCall", "[SimulatableBrawler][SubSimulationIntegrate]")
{
    const simulatableBrawler::StaticData staticData;
    const Bodies bodies = makeBodies();
    World world{ staticData, bodies };
    world.input = hadoukenPress();
    Lane viaContext;
    Lane direct;

    throughContext<dAttackMachineSimulation::SubSimulation>(viaContext, world);
    directMachine(direct, world);

    CHECK(viaContext.state.get<dAttackMachineSimulation::State>().m_activeAttackSequence == kHadoukenSequenceSentinel);
    CHECK(viaContext.state.get<brawlerProjectileSimulation::InitialConditions>().spawnRequestPending == 1u);
    CHECK(entriesOnBody(viaContext.journal, kCapsule) > 0u);
    requireSameTick(viaContext, direct);
}

TEST_CASE("Character.SubSimulationIntegrate.GuardEqualsTheDirectCall", "[SimulatableBrawler][SubSimulationIntegrate]")
{
    const simulatableBrawler::StaticData staticData;
    const Bodies bodies = makeBodies();
    World world{ staticData, bodies };
    world.input = swingPress();
    world.ground = brawlerGround::GroundSample{ glm::normalize(simFrame::kUp + 0.25f * simFrame::kForward) };
    Lane viaContext;
    Lane direct;

    throughContext<dAttackGuardSimulation::SubSimulation>(viaContext, world);
    directGuard(direct, world);

    CHECK(entriesOnBody(viaContext.journal, kGuard) > 0u);
    CHECK(entriesOnBody(viaContext.journal, kWeapon) == 0u);
    requireSameTick(viaContext, direct);
}

TEST_CASE("Character.SubSimulationIntegrate.ProjectileEqualsTheDirectCall", "[SimulatableBrawler][SubSimulationIntegrate]")
{
    const simulatableBrawler::StaticData staticData;
    const Bodies bodies = makeBodies();
    World world{ staticData, bodies };
    Lane viaContext;
    Lane direct;
    for (Lane* lane : { &viaContext, &direct })
    {
        auto& slots = lane->state.edit<brawlerProjectileSimulation::State>().slots;
        for (std::uint32_t slot = 0; slot < brawlerProjectileSimulation::kMaxProjectilePoolSize; ++slot)
        {
            slots[slot].spawnTick = kTick - 10u - slot;
            slots[slot].spawnPos = glm::vec3(static_cast<float>(slot), 0.5f, 1.f);
            slots[slot].spawnDir = simFrame::kForward;
        }
    }

    throughContext<brawlerProjectileSimulation::SubSimulation>(viaContext, world);
    directProjectile(direct, world);

    CHECK(entriesOnBody(viaContext.journal, kProjectile0) > 0u);
    CHECK(entriesOnBody(viaContext.journal, kProjectile1) > 0u);
    CHECK(entriesOnBody(viaContext.journal, kProjectile2) > 0u);
    requireSameTick(viaContext, direct);
}

TEST_CASE("Character.SubSimulationIntegrate.RadialEqualsTheDirectCall", "[SimulatableBrawler][SubSimulationIntegrate]")
{
    const simulatableBrawler::StaticData staticData;
    const Bodies bodies = makeBodies();
    World world{ staticData, bodies };
    world.input = swingPress();
    Lane viaContext;
    Lane direct;
    directMachine(viaContext, world);
    directMachine(direct, world);
    REQUIRE(viaContext.state.get<dAttackMachineSimulation::State>().m_currentState == DAttackState::Attacking);

    throughContext<dAttackRadialSimulation::SubSimulation>(viaContext, world);
    directRadial(direct, world);

    CHECK(entriesOnBody(viaContext.journal, kWeapon) > 0u);
    requireSameTick(viaContext, direct);
}

TEST_CASE("Character.SubSimulationIntegrate.RingoutEqualsTheDirectCall", "[SimulatableBrawler][SubSimulationIntegrate]")
{
    const simulatableBrawler::StaticData staticData;
    const Bodies bodies = makeBodies();
    World world{ staticData, bodies };
    Lane viaContext;
    Lane direct;
    for (Lane* lane : { &viaContext, &direct })
        lane->state.edit<brawlerMovementSimulation::State>().bodyState.position =
            simFrame::withHeight(glm::vec3(0.5f, 0.25f, 0.f), staticData.m_ringoutStaticData.killPlaneHeight - 1.f);

    throughContext<brawlerRingout::SubSimulation>(viaContext, world);
    directRingout(direct, world);

    CHECK(viaContext.derived.get<brawlerRingout::DerivedState>().diedThisTick);
    CHECK(viaContext.state.get<brawlerRingout::State>().respawnAtTick
        == kTick + staticData.m_ringoutStaticData.respawnDelayTicks);
    requireSameTick(viaContext, direct);
}

TEST_CASE("Character.SubSimulationIntegrate.MovementEqualsTheDirectCall", "[SimulatableBrawler][SubSimulationIntegrate]")
{
    const simulatableBrawler::StaticData staticData;
    const Bodies bodies = makeBodies();
    World world{ staticData, bodies };
    world.input = walkForward(0u);
    Lane viaContext;
    Lane direct;

    throughContext<brawlerMovementSimulation::SubSimulation>(viaContext, world);
    directMovement(direct, world);

    CHECK(entriesOnBody(viaContext.journal, kCapsule) > 0u);
    requireSameTick(viaContext, direct);
}

TEST_CASE("Character.SubSimulationIntegrate.GroundEqualsTheDirectCall", "[SimulatableBrawler][SubSimulationIntegrate]")
{
    const simulatableBrawler::StaticData staticData;
    const Bodies bodies = makeBodies();
    World world{ staticData, bodies };
    Lane viaContext;
    Lane direct;
    for (Lane* lane : { &viaContext, &direct })
        lane->query.scriptedSweeps = { tiltedFloor() };

    throughContext<brawlerGround::SubSimulation>(viaContext, world);
    directGround(direct, world);

    CHECK(viaContext.query.sweepCalls.size() > 0u);
    CHECK_FALSE(simFrameDetail::sameBits(viaContext.derived.get<brawlerGround::GroundSample>().normal, simFrame::kUp));
    requireSameTick(viaContext, direct);
}

// The seam-level pin of task A19's review N3: SimulatableBrawler::integrate builds its tick context with
// rooted == brawlerGuard::rootsCharacter(input). On a hold-guard tick the product's own integrate equals the six
// sub-simulations run through a context whose rooted is rootsCharacter(input), and differs from the same six with
// rooted false (movement writes its frozen flag), so a product site that hands the context anything else fails here.
TEST_CASE("Character.SubSimulationIntegrate.TheContextRootedIsRootsCharacterOnAHoldGuardTick",
    "[SimulatableBrawler][SubSimulationIntegrate]")
{
    const simulatableBrawler::StaticData staticData;
    const Bodies bodies = makeBodies();
    const simulatableBrawler::PlayerInput input = walkForward(brawlerMovementSimulation::kInputFlagHoldGuard);
    REQUIRE(brawlerGuard::rootsCharacter(input));

    struct BrawlerLane
    {
        SimulatableBrawler brawler;
        Phys phys{ 8u };
        Query query;
        callJournal::Journal journal;
        JPhys jphys{ phys, journal };
        JQuery jquery{ query, journal };

        BrawlerLane(const simulatableBrawler::StaticData& staticData, const Bodies& bodies)
            : brawler(staticData)
        {
            brawler.editPhysicsComposite() = bodies;
            brawler.setCharacterBindings(simulatableBrawler::CharacterBindings{ kCapsule });
            placeBodies(phys);
            journal.beginTick(kTick);
        }
    };

    const auto runTheSix = [&](BrawlerLane& lane, bool rooted) {
        simulatableBrawler::State& state = lane.brawler.editAllState().editState();
        Context context{
            .state = state,
            .input = input,
            .derived = lane.brawler.editAllState().editDerivedState(),
            .staticData = staticData,
            .bodies = lane.brawler.getPhysicsComposite(),
            .dt = kDt,
            .tick = kTick,
            .physics = lane.jphys,
            .query = lane.jquery,
            .characterBindings = lane.brawler.getCharacterBindings(),
            .rooted = rooted };
        integrateSubSimulation<brawlerGround::SubSimulation>(context);
        integrateSubSimulation<dAttackMachineSimulation::SubSimulation>(context);
        integrateSubSimulation<dAttackGuardSimulation::SubSimulation>(context);
        integrateSubSimulation<brawlerProjectileSimulation::SubSimulation>(context);
        integrateSubSimulation<dAttackRadialSimulation::SubSimulation>(context);
        integrateSubSimulation<brawlerRingout::SubSimulation>(context);
        integrateSubSimulation<brawlerMovementSimulation::SubSimulation>(context);
        integrateSubSimulation<brawlerPulse::SubSimulation>(context);
    };

    BrawlerLane product(staticData, bodies);
    BrawlerLane rootedContext(staticData, bodies);
    BrawlerLane unrootedContext(staticData, bodies);

    product.brawler.integrate(SimulationTimeStep(kTick, false, false, false, kDt), input, product.jphys, product.jquery,
        staticData);
    runTheSix(rootedContext, brawlerGuard::rootsCharacter(input));
    runTheSix(unrootedContext, false);

    // The pin can fail: the same six with rooted false leave another movement State.
    CHECK(wireBytesOf(rootedContext.brawler.getAllState().getState())
        != wireBytesOf(unrootedContext.brawler.getAllState().getState()));

    requireSameTick(product.journal, product.brawler.getAllState().getState(), product.brawler.getAllState().getDerivedState(),
        rootedContext.journal, rootedContext.brawler.getAllState().getState(),
        rootedContext.brawler.getAllState().getDerivedState());
}

#endif // WITH_LOW_LEVEL_TESTS
