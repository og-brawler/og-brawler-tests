// SPDX-License-Identifier: BUSL-1.1
// docs/MachineDifferentialTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "LegacyMachineOracle.h"

#include "OGBrawler/BrawlerCharacterBindings.h"
#include "OGBrawler/BrawlerGroundFrame.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSequence.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attack/AttackId.h"
#include "OGBrawler/Attack/HitReaction.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGSimulation/BodyId.h"
#include "OGSimulation/SimTrig.h"
#include "OGSimulation/SimulationDependencies.h"
#include "OGSimulation/SimulationFrame.h"

#include "../BrawlerSimulationMocks.h"

#include "glm/gtc/matrix_transform.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <string>
#include <type_traits>

namespace
{
namespace machineDifferential
{

using Phys = brawlerTestMocks::MockPhysicsAdapter;
using ProductionState = dAttackMachineSimulation::State;
using LegacyState = legacyMachine::dAttackMachineSimulation::State;

inline constexpr float kDt = 1.f / 60.f;
inline constexpr std::uint32_t kCharacterCount = 2u;
inline constexpr std::uint32_t kBodiesPerCharacter = 2u + brawlerProjectileSimulation::kMaxProjectilePoolSize;
inline constexpr std::uint64_t kClosedLoopSeed = 0xA0A0'2026'1207'0001ull;
inline constexpr std::uint64_t kOpenLoopSeed = 0xA0A0'2026'1207'0002ull;
inline constexpr std::uint32_t kClosedLoopTicks = 120000u;
inline constexpr std::uint32_t kOpenLoopTicks = 120000u;

static_assert(!std::is_same_v<LegacyState, ProductionState> && syncSize<LegacyState>() == syncSize<ProductionState>(),
    "the legacy machine State is a separate type with the production State's syncSize (the size only, not the field order); the "
    "differential compares them field by field");
static_assert(legacyMachine::kHadoukenCommitmentSeconds == kHadoukenCommitmentSeconds
    && legacyMachine::kHitFlinchDuration == kHitFlinchDuration && legacyMachine::kDAttackStateCount == kDAttackStateCount,
    "the legacy machine's constants are the production machine's at the copy");

template <typename MachineState>
using Composite = SimulationStateComposite<
    dAttackRadialSimulation::InitialConditions,
    dAttackRadialSimulation::State,
    MachineState,
    brawlerProjectileSimulation::InitialConditions,
    brawlerProjectileSimulation::State>;

struct Rng
{
    std::uint64_t state;

    std::uint64_t next()
    {
        state += 0x9E3779B97F4A7C15ull;
        std::uint64_t z = state;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }

    float unit() { return static_cast<float>(next() >> 40) * (1.f / 16777216.f); }
    bool chance(float p) { return unit() < p; }
    std::uint32_t below(std::uint32_t n) { return static_cast<std::uint32_t>(next() % n); }
    float range(float lo, float hi) { return lo + (hi - lo) * unit(); }
};

glm::vec3 planarDirection(float angle, float height)
{
    return glm::normalize(simFrame::fromForwardRight(glm::vec2(simTrig::cos(angle), simTrig::sin(angle)), height));
}

struct CharacterDriver
{
    bool left = false;
    bool right = false;
    glm::vec3 aim = simFrame::kForward;
    glm::vec3 moveWorld{ 0.f };
    glm::vec2 stick{ 0.f };
    glm::vec3 capsule{ 0.f };
    glm::vec3 groundNormal = simFrame::kUp;

    void stepButtons(Rng& rng)
    {
        if (rng.chance(0.07f))
            left = !left;
        if (rng.chance(0.07f))
            right = !right;
        if (rng.chance(0.02f))
            left = right = true;
        if (rng.chance(0.03f))
            left = right = false;
    }

    void stepAim(Rng& rng)
    {
        if (!rng.chance(0.04f))
            return;
        const std::uint32_t kind = rng.below(20u);
        if (kind < 2u)
            aim = simFrame::kForward;
        else if (kind < 3u)
            aim = -simFrame::kForward;
        else if (kind < 5u)
            aim = planarDirection(rng.range(-3.14159f, 3.14159f), rng.range(-0.4f, 0.4f));
        else
            aim = planarDirection(rng.range(-3.14159f, 3.14159f), 0.f);
    }

    void stepMove(Rng& rng)
    {
        if (!rng.chance(0.06f))
            return;
        const glm::vec3 aimFlat = glm::dot(simFrame::flatten(aim), simFrame::flatten(aim)) > 0.f
            ? glm::normalize(simFrame::flatten(aim))
            : simFrame::kForward;
        const float magnitude = rng.range(0.2f, 1.f);
        glm::vec3 direction{ 0.f };
        switch (rng.below(8u))
        {
        case 0u:
            moveWorld = glm::vec3(0.f);
            stick = glm::vec2(0.f);
            return;
        case 1u:
        case 2u:
            direction = -aimFlat;
            break;
        case 3u:
            direction = aimFlat;
            break;
        case 4u:
            direction = glm::normalize(glm::cross(simFrame::kUp, aimFlat));
            break;
        case 5u:
            direction = glm::normalize(glm::cross(aimFlat, simFrame::kUp));
            break;
        case 6u:
        {
            const float edge = 3.14159265f / 8.f + rng.range(-0.05f, 0.05f);
            const glm::vec2 back = -simFrame::forwardRight(aimFlat);
            const float c = simTrig::cos(edge);
            const float s = simTrig::sin(edge);
            direction = glm::normalize(simFrame::fromForwardRight(glm::vec2(back.x * c - back.y * s, back.x * s + back.y * c), 0.f));
            break;
        }
        default:
            direction = planarDirection(rng.range(-3.14159f, 3.14159f), 0.f);
            break;
        }
        moveWorld = direction * magnitude;
        stick = rng.chance(0.1f) ? glm::vec2(0.f) : simFrame::forwardRight(moveWorld);
    }

    void stepWorld(Rng& rng)
    {
        capsule += simFrame::fromForwardRight(glm::vec2(rng.range(-0.05f, 0.05f), rng.range(-0.05f, 0.05f)), 0.f);
        capsule = glm::clamp(capsule, glm::vec3(-10.f), glm::vec3(10.f));
        if (rng.chance(0.01f))
        {
            switch (rng.below(3u))
            {
            case 0u:
                groundNormal = simFrame::kUp;
                break;
            case 1u:
                groundNormal = glm::normalize(simFrame::kUp + 0.4f * simFrame::kForward);
                break;
            default:
                groundNormal = glm::normalize(simFrame::kUp + 0.3f * simFrame::kRight - 0.2f * simFrame::kForward);
                break;
            }
        }
    }

    dAttackMachineSimulation::PlayerInputView next(Rng& rng)
    {
        stepButtons(rng);
        stepAim(rng);
        stepMove(rng);
        stepWorld(rng);
        std::uint32_t action = 0u;
        if (rng.chance(0.025f))
            action = inputSequence::kHadoukenActionId;
        else if (rng.chance(0.005f))
            action = 7u;
        dAttackMachineSimulation::PlayerInputView view{};
        view.aimDirection = aim;
        view.attackLeft = left;
        view.attackRight = right;
        view.moveDirection = stick;
        view.moveDirectionWorld = moveWorld;
        view.triggeredActionId = action;
        return view;
    }
};

legacyMachine::dAttackMachineSimulation::PlayerInputView legacyView(const dAttackMachineSimulation::PlayerInputView& in)
{
    legacyMachine::dAttackMachineSimulation::PlayerInputView view{};
    view.aimDirection = in.aimDirection;
    view.attackLeft = in.attackLeft;
    view.attackRight = in.attackRight;
    view.moveDirection = in.moveDirection;
    view.moveDirectionWorld = in.moveDirectionWorld;
    view.triggeredActionId = in.triggeredActionId;
    return view;
}

template <typename MachineState>
struct Lane
{
    Composite<MachineState> state;
    dAttackRadialSimulation::DerivedState radialDerived;
    brawlerProjectileSimulation::DerivedState projectileDerived;
    simulatableBrawler::CharacterBindings characterBindings;
    dAttackRadialSimulation::RuntimeBindings radialBindings;
    std::array<brawlerProjectileSimulation::RuntimeBindings, brawlerProjectileSimulation::kMaxProjectilePoolSize> projectileBindings;

    explicit Lane(std::uint32_t character, const simulatableBrawler::StaticData& staticData)
    {
        const std::uint32_t base = character * kBodiesPerCharacter;
        characterBindings.capsuleBodyId = BodyId{ base };
        radialBindings.ownBodyId = BodyId{ base + 1u };
        radialBindings.parentBodyId = BodyId{ base };
        radialBindings.attachmentOffset = dAttackRadialSimulation::PhysicsDeclaration::attachmentOffset(staticData.m_attackSimulationStaticData);
        for (std::uint32_t slot = 0; slot < projectileBindings.size(); ++slot)
        {
            projectileBindings[slot].ownBodyId = BodyId{ base + 2u + slot };
            projectileBindings[slot].parentBodyId = BodyId{ base };
            projectileBindings[slot].attachmentOffset = glm::vec3(0.f);
        }
    }

    const MachineState& machine() const { return state.template get<MachineState>(); }
    const dAttackRadialSimulation::InitialConditions& radialIc() const { return state.template get<dAttackRadialSimulation::InitialConditions>(); }
    const dAttackRadialSimulation::State& radial() const { return state.template get<dAttackRadialSimulation::State>(); }
    const brawlerProjectileSimulation::InitialConditions& projectileIc() const { return state.template get<brawlerProjectileSimulation::InitialConditions>(); }
    const brawlerProjectileSimulation::State& projectiles() const { return state.template get<brawlerProjectileSimulation::State>(); }
};

struct TickEvents
{
    dAttackMachineSimulation::PlayerInputView input;
    brawlerHitRouting::derivedState::InboundHit inbound;
    brawlerGround::GroundSample ground;
    std::array<brawlerProjectileSimulation::SlotDetection, brawlerProjectileSimulation::kMaxProjectilePoolSize> detections{};
};

template <typename MachineState>
void stepMachine(Lane<MachineState>& lane, Phys& phys, const simulatableBrawler::StaticData& staticData, std::uint32_t tick,
    const TickEvents& events)
{
    if constexpr (std::is_same_v<MachineState, LegacyState>)
    {
        namespace machine = legacyMachine::dAttackMachineSimulation;
        const machine::IntegrationUtils<Phys> utils(kDt, tick, staticData.m_attackSequences, phys, staticData.m_projectileStaticData);
        const machine::PlayerInputView view = legacyView(events.input);
        auto deps = makeDependencies<machine::Dependencies>(lane.state);
        machine::integrate3(kDt, machine::AllInput<Phys>(view, utils), deps, lane.characterBindings, events.inbound, events.ground);
    }
    else
    {
        namespace machine = dAttackMachineSimulation;
        const machine::IntegrationUtils<Phys> utils(kDt, tick, staticData.m_attackSequences, phys, staticData.m_projectileStaticData);
        SimulationComposite<brawlerGround::GroundSample, brawlerHitRouting::derivedState::InboundHit> derived(events.ground, events.inbound);
        auto deps = makeDependencies<machine::Dependencies>(lane.state, derived);
        machine::integrate3(kDt, machine::AllInput<Phys>(events.input, utils), deps, lane.characterBindings);
    }
}

template <typename MachineState>
void stepProjectile(Lane<MachineState>& lane, Phys& phys, const simulatableBrawler::StaticData& staticData, std::uint32_t tick,
    const TickEvents& events)
{
    namespace projectile = brawlerProjectileSimulation;
    lane.projectileDerived.detectedThisTick = events.detections;
    const projectile::IntegrationUtils<Phys> utils(kDt, tick, phys);
    SimulationComposite<projectile::DerivedState> derivedComposite(std::move(lane.projectileDerived));
    auto deps = makeDependencies<projectile::Dependencies>(lane.state, derivedComposite);
    const projectile::PlayerInputView projectileInput{};
    projectile::integrate(kDt, projectile::AllInput<Phys>(projectileInput, utils), staticData.m_projectileStaticData, deps,
        lane.projectileBindings);
    lane.projectileDerived = std::move(derivedComposite.edit<projectile::DerivedState>());
    lane.projectileDerived.detectedThisTick = {};
}

template <typename MachineState>
void stepRadial(Lane<MachineState>& lane, Phys& phys, const simulatableBrawler::StaticData& staticData)
{
    namespace radial = dAttackRadialSimulation;
    const radial::IntegrationUtils<Phys> utils(kDt, phys);
    SimulationComposite<radial::DerivedState> derivedComposite(std::move(lane.radialDerived));
    auto deps = makeDependencies<radial::Dependencies>(lane.state, derivedComposite);
    const radial::PlayerInputView radialInput{};
    radial::integrate(kDt, radial::AllInput<Phys>(radialInput, utils), staticData.m_attackSimulationStaticData, deps,
        lane.radialBindings);
    lane.radialDerived = std::move(derivedComposite.edit<radial::DerivedState>());
}

bool radialIsDamaging(const dAttackRadialSimulation::State& radial, const dAttackRadialSimulation::InitialConditions& ic,
    const simulatableBrawler::StaticData& staticData)
{
    const auto& sequences = staticData.m_attackSequences;
    if (!isRealAttackSequence(radial.currenSequenceId) || radial.currenSequenceId >= sequences.size()
        || radial.currenSequenceId != ic.activeAttackSequence)
        return false;
    const DAttackRadialSequence& sequence = sequences[radial.currenSequenceId];
    for (unsigned int point = 0; point + 1u < sequence.getAttackPointCount(); ++point)
    {
        if (radial.attackTimer >= sequence.getAttackPointTime(point) && radial.attackTimer < sequence.getAttackPointTime(point + 1u))
            return sequence.getDAttackRadialSequenceState(point) == DAttackRadialSequenceState::Damaging;
    }
    return false;
}

struct FirstDifference
{
    std::string text;

    bool found() const { return !text.empty(); }

    void note(const std::string& where, const std::string& field, const std::string& legacy, const std::string& production)
    {
        if (text.empty())
            text = where + " field=" + field + " legacy=" + legacy + " production=" + production;
    }

    void bits(const std::string& where, const std::string& field, float legacy, float production)
    {
        if (std::bit_cast<std::uint32_t>(legacy) != std::bit_cast<std::uint32_t>(production))
            note(where, field, hexFloat(legacy), hexFloat(production));
    }

    void bits(const std::string& where, const std::string& field, const glm::vec3& legacy, const glm::vec3& production)
    {
        bits(where, field + ".x", legacy.x, production.x);
        bits(where, field + ".y", legacy.y, production.y);
        bits(where, field + ".z", legacy.z, production.z);
    }

    void bits(const std::string& where, const std::string& field, const glm::quat& legacy, const glm::quat& production)
    {
        bits(where, field + ".w", legacy.w, production.w);
        bits(where, field + ".x", legacy.x, production.x);
        bits(where, field + ".y", legacy.y, production.y);
        bits(where, field + ".z", legacy.z, production.z);
    }

    void same(const std::string& where, const std::string& field, std::uint64_t legacy, std::uint64_t production)
    {
        if (legacy != production)
            note(where, field, std::to_string(legacy), std::to_string(production));
    }

    static std::string hexFloat(float value)
    {
        char buffer[48];
        std::snprintf(buffer, sizeof(buffer), "%.9g(0x%08X)", double(value), std::bit_cast<std::uint32_t>(value));
        return buffer;
    }
};

void compareBodyState(FirstDifference& diff, const std::string& where, const std::string& field, const PhysicsBodyState& legacy,
    const PhysicsBodyState& production)
{
    diff.bits(where, field + ".position", legacy.position, production.position);
    diff.bits(where, field + ".rotation", legacy.rotation, production.rotation);
    diff.bits(where, field + ".linearVelocity", legacy.linearVelocity, production.linearVelocity);
    diff.bits(where, field + ".angularVelocity", legacy.angularVelocity, production.angularVelocity);
}

void compareLanes(FirstDifference& diff, const std::string& where, const Lane<LegacyState>& legacy, const Lane<ProductionState>& production,
    bool includeRadialState)
{
    const LegacyState& lm = legacy.machine();
    const ProductionState& pm = production.machine();
    diff.same(where, "machine.m_currentState", static_cast<std::uint64_t>(lm.m_currentState), static_cast<std::uint64_t>(pm.m_currentState));
    diff.bits(where, "machine.m_timeInCurrentState", lm.m_timeInCurrentState, pm.m_timeInCurrentState);
    diff.same(where, "machine.m_activeAttackSequence", lm.m_activeAttackSequence, pm.m_activeAttackSequence);
    diff.same(where, "machine.m_queuedAttackSequence", lm.m_queuedAttackSequence, pm.m_queuedAttackSequence);
    diff.same(where, "machine.m_hitReaction", static_cast<std::uint64_t>(lm.m_hitReaction), static_cast<std::uint64_t>(pm.m_hitReaction));
    diff.bits(where, "machine.m_flinchDuration", lm.m_flinchDuration, pm.m_flinchDuration);
    diff.same(where, "machine.m_attackEndTick", lm.m_attackEndTick, pm.m_attackEndTick);

    diff.bits(where, "radialIC.initialAimAngle", legacy.radialIc().initialAimAngle, production.radialIc().initialAimAngle);
    diff.bits(where, "radialIC.initialAimRotationAxis", legacy.radialIc().initialAimRotationAxis, production.radialIc().initialAimRotationAxis);
    diff.same(where, "radialIC.activeAttackSequence", legacy.radialIc().activeAttackSequence, production.radialIc().activeAttackSequence);

    if (includeRadialState)
    {
        diff.bits(where, "radial.attackTimer", legacy.radial().attackTimer, production.radial().attackTimer);
        diff.same(where, "radial.currenSequenceId", legacy.radial().currenSequenceId, production.radial().currenSequenceId);
        compareBodyState(diff, where, "radial.bodyState", legacy.radial().bodyState, production.radial().bodyState);
        for (std::size_t index = 0; index < legacy.radial().hitTargets.size(); ++index)
            diff.same(where, "radial.hitTargets" + std::to_string(index), static_cast<std::uint64_t>(legacy.radial().hitTargets[index]),
                static_cast<std::uint64_t>(production.radial().hitTargets[index]));
    }

    diff.same(where, "projectileIC.spawnRequestPending", legacy.projectileIc().spawnRequestPending, production.projectileIc().spawnRequestPending);
    diff.bits(where, "projectileIC.spawnPos", legacy.projectileIc().spawnPos, production.projectileIc().spawnPos);
    diff.bits(where, "projectileIC.spawnDir", legacy.projectileIc().spawnDir, production.projectileIc().spawnDir);

    const auto& ls = legacy.projectiles().slots;
    const auto& ps = production.projectiles().slots;
    diff.same(where, "projectile.slots.size", ls.size(), ps.size());
    for (std::size_t slot = 0; slot < ls.size() && slot < ps.size(); ++slot)
    {
        const std::string name = "projectile.slot" + std::to_string(slot);
        diff.same(where, name + ".spawnTick", ls[slot].spawnTick, ps[slot].spawnTick);
        diff.bits(where, name + ".spawnPos", ls[slot].spawnPos, ps[slot].spawnPos);
        diff.bits(where, name + ".spawnDir", ls[slot].spawnDir, ps[slot].spawnDir);
        diff.same(where, name + ".endTick", ls[slot].endTick, ps[slot].endTick);
        diff.same(where, name + ".endReason", ls[slot].endReason, ps[slot].endReason);
        compareBodyState(diff, where, name + ".bodyState", ls[slot].bodyState, ps[slot].bodyState);
    }
}

void compareAdapters(FirstDifference& diff, const std::string& where, const Phys& legacy, const Phys& production)
{
    for (std::size_t body = 0; body < legacy.bodies.size(); ++body)
    {
        const std::string name = "adapter.body" + std::to_string(body);
        for (glm::length_t column = 0; column < 4; ++column)
            for (glm::length_t row = 0; row < 4; ++row)
                diff.bits(where, name + ".transform[" + std::to_string(column) + "][" + std::to_string(row) + "]",
                    legacy.bodies[body].transform[column][row], production.bodies[body].transform[column][row]);
        diff.bits(where, name + ".linearVelocity", legacy.bodies[body].linearVelocity, production.bodies[body].linearVelocity);
    }
}

template <typename MachineState>
std::string pairingViolation(const Lane<MachineState>& lane)
{
    if (lane.machine().m_activeAttackSequence == lane.radialIc().activeAttackSequence)
        return {};
    return "m_activeAttackSequence=" + std::to_string(lane.machine().m_activeAttackSequence)
        + " radialIC.activeAttackSequence=" + std::to_string(lane.radialIc().activeAttackSequence);
}

struct Coverage
{
    std::array<std::uint32_t, 5> swingStarts{};
    std::uint32_t followUpChains = 0;
    std::uint32_t dualPressRestarts = 0;
    std::uint32_t dualPressQueuedChains = 0;
    std::uint32_t hadoukensFromIdle = 0;
    std::uint32_t hadoukenRepeats = 0;
    std::uint32_t heldProjectilePressesAtIdle = 0;
    std::uint32_t heldProjectileDeferredFollowUps = 0;
    std::uint32_t guardFlinches = 0;
    std::uint32_t hitFlinches = 0;
    std::uint32_t projectileSpawns = 0;
    std::uint32_t guardBlocksInjected = 0;
    std::uint32_t hitsInjected = 0;

    void print(const char* label, std::uint64_t seed, std::uint32_t ticks, bool deferredFollowUpsCounted) const
    {
        const std::string deferred = deferredFollowUpsCounted ? std::to_string(heldProjectileDeferredFollowUps) : std::string("notCounted");
        std::printf("[MachineDifferential.coverage] %s seed=0x%016llX ticks=%u swingStarts(0,1,2,3,4)=(%u,%u,%u,%u,%u) followUpChains=%u "
                    "dualPressRestarts=%u dualPressQueuedChains=%u hadoukensFromIdle=%u hadoukenRepeats=%u heldProjectilePressesAtIdle=%u "
                    "heldProjectileDeferredFollowUps=%s guardFlinches=%u hitFlinches=%u projectileSpawns=%u guardBlocksInjected=%u "
                    "hitsInjected=%u\n",
            label, static_cast<unsigned long long>(seed), ticks, swingStarts[0], swingStarts[1], swingStarts[2], swingStarts[3], swingStarts[4],
            followUpChains, dualPressRestarts, dualPressQueuedChains, hadoukensFromIdle, hadoukenRepeats, heldProjectilePressesAtIdle,
            deferred.c_str(), guardFlinches, hitFlinches, projectileSpawns, guardBlocksInjected, hitsInjected);
    }
};

void countDeferredFollowUp(Coverage& coverage, const ProductionState& before, const dAttackRadialSimulation::State& radialBefore,
    const dAttackRadialSimulation::InitialConditions& radialIcBefore, const TickEvents& events)
{
    const dAttackMachineSimulation::PlayerInputView& input = events.input;
    if (before.m_currentState != DAttackState::Attacking || events.inbound.wasHitThisTick || events.inbound.wasGuardBlockedThisTick)
        return;
    if (!(radialBefore.attackTimer > 0.3) || before.m_queuedAttackSequence != InvalidAttackSequenceId)
        return;
    if (isRealAttackSequence(before.m_activeAttackSequence) && input.attackLeft && input.attackRight)
        return;
    if (!dAttackMachineSimulation::wantsHeldProjectile(input))
        return;
    const unsigned int pressedSide
        = dAttackDirection::classify(input.aimDirection, glm::vec3(input.moveDirectionWorld), glm::vec2(input.moveDirection));
    if (dAttackMachineSimulation::followUpSequenceFor(radialIcBefore.activeAttackSequence, pressedSide) != InvalidAttackSequenceId)
        ++coverage.heldProjectileDeferredFollowUps;
}

void countTransition(Coverage& coverage, const ProductionState& before, const ProductionState& after,
    const dAttackMachineSimulation::PlayerInputView& input, const brawlerProjectileSimulation::State& projectiles, std::uint32_t tick)
{
    const bool wasAttacking = before.m_currentState == DAttackState::Attacking;
    const bool isAttacking = after.m_currentState == DAttackState::Attacking;
    if (before.m_currentState == DAttackState::Idle && dAttackMachineSimulation::wantsHeldProjectile(input))
        ++coverage.heldProjectilePressesAtIdle;
    if (isAttacking && !wasAttacking && isRealAttackSequence(after.m_activeAttackSequence) && after.m_activeAttackSequence < 5u)
        ++coverage.swingStarts[after.m_activeAttackSequence];
    if (isAttacking && wasAttacking && after.m_activeAttackSequence != before.m_activeAttackSequence)
    {
        if (after.m_activeAttackSequence == 2u || after.m_activeAttackSequence == 3u)
            ++coverage.followUpChains;
        if (after.m_activeAttackSequence == 4u && before.m_queuedAttackSequence == 4u)
            ++coverage.dualPressQueuedChains;
        else if (after.m_activeAttackSequence == 4u)
            ++coverage.dualPressRestarts;
    }
    if (after.m_activeAttackSequence == kHadoukenSequenceSentinel && !(wasAttacking && before.m_activeAttackSequence == kHadoukenSequenceSentinel))
        ++coverage.hadoukensFromIdle;
    if (after.m_activeAttackSequence == kHadoukenSequenceSentinel && before.m_activeAttackSequence == kHadoukenSequenceSentinel
        && wasAttacking && after.m_attackEndTick != before.m_attackEndTick)
        ++coverage.hadoukenRepeats;
    if (after.m_currentState == DAttackState::GuardFlinch && before.m_currentState != DAttackState::GuardFlinch)
        ++coverage.guardFlinches;
    if (after.m_currentState == DAttackState::HitFlinch && (before.m_currentState != DAttackState::HitFlinch || after.m_timeInCurrentState == 0.f))
        ++coverage.hitFlinches;
    for (const auto& slot : projectiles.slots)
        coverage.projectileSpawns += slot.spawnTick == tick ? 1u : 0u;
}

struct Rig
{
    simulatableBrawler::StaticData staticData;
    Phys legacyPhys{ kCharacterCount * kBodiesPerCharacter };
    Phys productionPhys{ kCharacterCount * kBodiesPerCharacter };
    std::array<Lane<LegacyState>, kCharacterCount> legacy{ Lane<LegacyState>(0u, staticData), Lane<LegacyState>(1u, staticData) };
    std::array<Lane<ProductionState>, kCharacterCount> production{ Lane<ProductionState>(0u, staticData),
        Lane<ProductionState>(1u, staticData) };
    std::array<CharacterDriver, kCharacterCount> drivers{};

    Rig()
    {
        drivers[0].capsule = simFrame::fromForwardRight(glm::vec2(-2.f, 0.f), 0.f);
        drivers[1].capsule = simFrame::fromForwardRight(glm::vec2(2.f, 0.f), 0.f);
    }

    void placeCapsule(std::uint32_t character, const glm::vec3& position)
    {
        const BodyId capsule = legacy[character].characterBindings.capsuleBodyId;
        legacyPhys.bodies[capsule.value].transform = glm::translate(glm::mat4(1.f), position);
        productionPhys.bodies[capsule.value].transform = glm::translate(glm::mat4(1.f), position);
    }

    TickEvents eventsFor(std::uint32_t character, Rng& rng, bool closedLoop, std::uint32_t tick, Coverage& coverage)
    {
        TickEvents events;
        events.input = drivers[character].next(rng);
        events.ground.normal = drivers[character].groundNormal;
        if (rng.chance(0.004f))
        {
            events.inbound.wasHitThisTick = true;
            events.inbound.reactionKind = rng.chance(0.5f) ? HitReactionKind::Knockback : HitReactionKind::Stun;
            events.inbound.flinchDuration = rng.range(0.05f, 0.9f);
            ++coverage.hitsInjected;
        }
        const Lane<LegacyState>& reference = legacy[character];
        const bool blockReachable = closedLoop ? radialIsDamaging(reference.radial(), reference.radialIc(), staticData) : true;
        if (blockReachable && rng.chance(closedLoop ? 0.015f : 0.05f))
        {
            events.inbound.wasGuardBlockedThisTick = true;
            ++coverage.guardBlocksInjected;
        }
        for (std::size_t slot = 0; slot < events.detections.size(); ++slot)
        {
            if (!reference.projectiles().slots[slot].isAlive(tick) || !rng.chance(0.01f))
                continue;
            auto& detection = events.detections[slot];
            switch (rng.below(3u))
            {
            case 0u:
                detection.outcome = brawlerProjectileSimulation::SlotOutcome::Hit;
                break;
            case 1u:
                detection.outcome = brawlerProjectileSimulation::SlotOutcome::BlockedByGuard;
                break;
            default:
                detection.outcome = brawlerProjectileSimulation::SlotOutcome::CancelledByProjectile;
                break;
            }
            detection.struckRootBodyId = legacy[1u - character].characterBindings.capsuleBodyId;
            detection.objectPosition = drivers[1u - character].capsule;
            detection.targetRootPosition = drivers[1u - character].capsule;
        }
        return events;
    }

    void fuzzRadialState(Rng& rng, std::uint32_t character)
    {
        dAttackRadialSimulation::State fuzzed = legacy[character].radial();
        const std::uint32_t pick = rng.below(8u);
        fuzzed.currenSequenceId = pick < 5u ? pick : (pick == 5u ? InvalidAttackSequenceId : kHadoukenSequenceSentinel);
        fuzzed.attackTimer = rng.chance(0.1f) ? 0.f : rng.range(0.f, 0.8f);
        legacy[character].state.template edit<dAttackRadialSimulation::State>() = fuzzed;
        production[character].state.template edit<dAttackRadialSimulation::State>() = fuzzed;
    }

    struct Outcome
    {
        std::string firstDivergence;
        std::string firstPairingViolation;
        Coverage coverage;
    };

    Outcome run(std::uint64_t seed, std::uint32_t ticks, bool closedLoop)
    {
        Rng rng{ seed };
        Outcome outcome;
        for (std::uint32_t tick = 1u; tick <= ticks; ++tick)
        {
            for (std::uint32_t character = 0; character < kCharacterCount; ++character)
            {
                if (!closedLoop)
                    fuzzRadialState(rng, character);
                const TickEvents events = eventsFor(character, rng, closedLoop, tick, outcome.coverage);
                placeCapsule(character, drivers[character].capsule);
                const ProductionState before = production[character].machine();
                const dAttackRadialSimulation::State radialBefore = production[character].radial();
                const dAttackRadialSimulation::InitialConditions radialIcBefore = production[character].radialIc();

                stepMachine(legacy[character], legacyPhys, staticData, tick, events);
                stepMachine(production[character], productionPhys, staticData, tick, events);
                stepProjectile(legacy[character], legacyPhys, staticData, tick, events);
                stepProjectile(production[character], productionPhys, staticData, tick, events);
                if (closedLoop)
                {
                    stepRadial(legacy[character], legacyPhys, staticData);
                    stepRadial(production[character], productionPhys, staticData);
                }

                countTransition(outcome.coverage, before, production[character].machine(), events.input, production[character].projectiles(), tick);
                if (closedLoop)
                    countDeferredFollowUp(outcome.coverage, before, radialBefore, radialIcBefore, events);

                const std::string where = "tick=" + std::to_string(tick) + " character=" + std::to_string(character);
                FirstDifference diff;
                compareLanes(diff, where, legacy[character], production[character], closedLoop);
                if (closedLoop)
                    compareAdapters(diff, where, legacyPhys, productionPhys);
                if (diff.found() && outcome.firstDivergence.empty())
                    outcome.firstDivergence = diff.text;
                if (closedLoop && outcome.firstPairingViolation.empty())
                {
                    const std::string violation = pairingViolation(production[character]);
                    if (!violation.empty())
                        outcome.firstPairingViolation = where + " " + violation;
                }
                if (!outcome.firstDivergence.empty())
                    return outcome;
            }
            legacyPhys.clearRecordedCalls();
            productionPhys.clearRecordedCalls();
        }
        return outcome;
    }
};

} // namespace machineDifferential
} // namespace

TEST_CASE("DAttack.MachineDifferential.ClosedLoopMatchesTheLegacyMachine", "[DAttack][MachineDifferential]")
{
    using namespace machineDifferential;
    Rig rig;
    const Rig::Outcome outcome = rig.run(kClosedLoopSeed, kClosedLoopTicks, true);
    outcome.coverage.print("closedLoop", kClosedLoopSeed, kClosedLoopTicks, true);
    if (!outcome.firstDivergence.empty())
        std::printf("[MachineDifferential.firstDivergence] closedLoop %s\n", outcome.firstDivergence.c_str());
    if (!outcome.firstPairingViolation.empty())
        std::printf("[MachineDifferential.firstPairingViolation] closedLoop %s\n", outcome.firstPairingViolation.c_str());

    CHECK(outcome.firstDivergence == "");
    CHECK(outcome.firstPairingViolation == "");

    const Coverage& c = outcome.coverage;
    CHECK(c.swingStarts[0] >= 100u);
    CHECK(c.swingStarts[1] >= 100u);
    CHECK(c.swingStarts[4] >= 100u);
    CHECK(c.followUpChains >= 20u);
    CHECK(c.dualPressRestarts >= 10u);
    CHECK(c.dualPressQueuedChains >= 10u);
    CHECK(c.hadoukensFromIdle >= 100u);
    CHECK(c.hadoukenRepeats >= 10u);
    CHECK(c.heldProjectilePressesAtIdle >= 100u);
    CHECK(c.heldProjectileDeferredFollowUps >= 25u);
    CHECK(c.guardFlinches >= 50u);
    CHECK(c.hitFlinches >= 100u);
    CHECK(c.projectileSpawns >= 100u);
}

TEST_CASE("DAttack.MachineDifferential.OpenLoopStressMatchesTheLegacyMachine", "[DAttack][MachineDifferential]")
{
    using namespace machineDifferential;
    Rig rig;
    const Rig::Outcome outcome = rig.run(kOpenLoopSeed, kOpenLoopTicks, false);
    outcome.coverage.print("openLoop", kOpenLoopSeed, kOpenLoopTicks, false);
    if (!outcome.firstDivergence.empty())
        std::printf("[MachineDifferential.firstDivergence] openLoop %s\n", outcome.firstDivergence.c_str());

    CHECK(outcome.firstDivergence == "");
    CHECK(outcome.coverage.hadoukensFromIdle >= 100u);
    CHECK(outcome.coverage.guardFlinches >= 100u);
}

#endif
