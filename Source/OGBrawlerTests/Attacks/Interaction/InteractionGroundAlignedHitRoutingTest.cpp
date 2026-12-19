// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

#include "OGBrawler/Attack/BrawlerHitRoutingSystem.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
#include "OGBrawler/Attack/HitTargets.h"
#include "OGBrawler/Attacks/Projectile/ProjectileHitDetectionSystem.h"
#include "OGBrawler/Attacks/Projectile/ProjectileHitReport.h"
#include "OGBrawler/Attacks/Radial/RadialHitDetectionSystem.h"
#include "OGBrawler/Attacks/Radial/RadialHitReport.h"
#include "OGBrawler/Attack/HitReaction.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <type_traits>

#include "catch_amalgamated.hpp"

#include "glm/geometric.hpp"
#include "glm/gtc/matrix_transform.hpp"
#include "glm/mat3x3.hpp"
#include "glm/mat4x4.hpp"
#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "glm/vec4.hpp"

#include "OGBrawler/Attacks/Radial/DAttackDirectionClassifier.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SimulationObjectStorage.h"
#include "OGSimulation/SimulationSerialization.h"
#include "OGSimulation/SimulationTimeContext.h"
#include "OGSimulation/StorageView.h"
#include "OGSimulation/SurfaceFrame.h"

using brawlerRadial::HitDirectionSource;

static_assert(std::is_aggregate_v<HitReactionSpec>);
static_assert(!Serializable<brawlerHitRouting::derivedState::InboundHit>);
static_assert(static_cast<std::uint8_t>(HitDirectionSource::SwingTangent) == 0u);

template <typename RowT>
constexpr bool rowHasDirectionSource = requires(const RowT& row) { row.directionSource; };
template <typename RowT>
constexpr bool rowHasAuthoredDirection = requires(const RowT& row) { row.authoredDirection; };

static_assert(!rowHasDirectionSource<HitReactionSpec> && rowHasDirectionSource<brawlerRadial::MeleeHitReactionSpec>,
    "HitReactionSpec, the projectile rows' type (m_projectileHitReaction, m_projectileHitOnFlinchReaction), has no "
    "directionSource: a projectile hit's direction is the shot's spawnDir, and the row can no longer carry a source for "
    "it to ignore. Was GroundAlignedHitRouting.ShippedRowsKeepTheSwingTangentSource's two projectile checks and the "
    "authored-row arm of ProjectileOnFlinchKnockbackWritesTheSpawnDirection (og-brawler-feature-separation A12a, OQ6).");
static_assert(!rowHasAuthoredDirection<HitReactionSpec> && rowHasAuthoredDirection<brawlerRadial::MeleeHitReactionSpec>,
    "HitReactionSpec, the projectile rows' type (m_projectileHitReaction, m_projectileHitOnFlinchReaction), has no "
    "authoredDirection: the projectile ignored a row's authored direction, and now the row cannot carry one. Was "
    "the authored-row arm of GroundAlignedHitRouting.ProjectileOnFlinchKnockbackWritesTheSpawnDirection and "
    "ShippedRowsKeepTheSwingTangentSource's two projectile checks (og-brawler-feature-separation A12a, OQ6).");

namespace groundAlignedHitRoutingTests
{
namespace
{
    constexpr unsigned int kAttacker = 0u;
    constexpr unsigned int kTarget = 1u;

    const glm::vec3 kThirtyDegreeNormal(0.f, std::cos(glm::radians(30.f)), std::sin(glm::radians(30.f)));

    struct Rig
    {
        simulatableBrawler::StaticData staticData;
        SimulationObjectStorage<SimulatableBrawler> storage;
        brawlerHitRouting::System system;

        Rig()
        {
            storage.add<SimulatableBrawler>(kAttacker, SimulatableBrawler(staticData));
            storage.add<SimulatableBrawler>(kTarget, SimulatableBrawler(staticData));
            brawler(kAttacker).setCharacterBindings({ BodyId{ 10u } });
            brawler(kTarget).setCharacterBindings({ BodyId{ 11u } });
            system.onCharacterRegistered(kAttacker, makeSystemView<brawlerHitRouting::System::OnCharacterRegistered>(storage), staticData);
            system.onCharacterRegistered(kTarget, makeSystemView<brawlerHitRouting::System::OnCharacterRegistered>(storage), staticData);
        }

        SimulatableBrawler& brawler(unsigned int id) { return storage.get<SimulatableBrawler>(id); }

        void setPositions(const glm::vec3& attacker, const glm::vec3& target)
        {
            brawler(kAttacker).editAllState().editState().edit<brawlerMovementSimulation::State>().bodyState.position = attacker;
            brawler(kTarget).editAllState().editState().edit<brawlerMovementSimulation::State>().bodyState.position = target;
        }

        void setAim(float angle, const glm::vec3& axis)
        {
            auto& ic = brawler(kAttacker).editAllState().editState().edit<dAttackRadialSimulation::InitialConditions>();
            ic.initialAimAngle = angle;
            ic.initialAimRotationAxis = axis;
        }

        void raiseMelee(unsigned int sequenceId, const glm::vec3& swingTangent)
        {
            brawler(kAttacker).editAllState().editState().edit<dAttackRadialSimulation::State>().currenSequenceId = sequenceId;
            dAttackRadialSimulation::DAttackHit hit{};
            hit.hitRootBodyId = BodyId{ 11u };
            hit.swingTangent = swingTangent;
            hit.targetId = static_cast<SimCharacterId>(kTarget);
            brawler(kAttacker).editAllState().editDerivedState().edit<dAttackRadialSimulation::DerivedState>()
                .editHitsThisTick().push_back(hit);
        }

        void raiseProjectile(const glm::vec3& spawnDir, bool targetFlinching)
        {
            if (targetFlinching)
                brawler(kTarget).editAllState().editState().edit<dAttackMachineSimulation::State>().m_currentState = DAttackState::HitFlinch;
            auto& slot = brawler(kAttacker).editAllState().editState().edit<brawlerProjectileSimulation::State>().slots[0];
            slot.spawnTick = 1u;
            slot.spawnDir = spawnDir;
            auto& detected = brawler(kAttacker).editAllState().editDerivedState()
                .edit<brawlerProjectileSimulation::DerivedState>().detectedThisTick[0];
            detected.outcome = brawlerProjectileSimulation::SlotOutcome::Hit;
            detected.struckRootBodyId = BodyId{ 11u };
        }

        void reportPosedHits()
        {
            auto radial = makeSystemView<brawlerRadial::HitDetectionPreIntegrate>(storage).of<SimulatableBrawler>().sortedById();
            const brawlerAttack::HitTargets radialTargets(radial);
            for (auto& attacker : radial)
                brawlerRadial::reportHits(attacker, radialTargets, staticData,
                    attacker.deps.externalDerived.edit<brawlerHitRouting::derivedState::ReportedHits>());
            auto projectile = makeSystemView<brawlerProjectile::HitDetectionPreIntegrate>(storage).of<SimulatableBrawler>().sortedById();
            const brawlerAttack::HitTargets projectileTargets(projectile);
            for (auto& attacker : projectile)
                brawlerProjectile::reportHits(attacker, projectileTargets, staticData,
                    attacker.deps.externalDerived.edit<brawlerHitRouting::derivedState::ReportedHits>());
        }

        const brawlerHitRouting::derivedState::InboundHit& route()
        {
            reportPosedHits();
            system.preIntegrate(SimulationTimeStep(5u, false, false, false, 1.f / 60.f),
                makeSystemView<brawlerHitRouting::System::PreIntegrate>(storage), staticData);
            return brawler(kTarget).getAllState().getDerivedState().get<brawlerHitRouting::derivedState::InboundHit>();
        }
    };

    bool sameBits(const glm::vec2& a, const glm::vec2& b)
    {
        return std::bit_cast<std::uint32_t>(a.x) == std::bit_cast<std::uint32_t>(b.x)
            && std::bit_cast<std::uint32_t>(a.y) == std::bit_cast<std::uint32_t>(b.y);
    }

    bool sameBits(const glm::vec3& a, const glm::vec3& b)
    {
        return std::bit_cast<std::uint32_t>(a.x) == std::bit_cast<std::uint32_t>(b.x)
            && std::bit_cast<std::uint32_t>(a.y) == std::bit_cast<std::uint32_t>(b.y)
            && std::bit_cast<std::uint32_t>(a.z) == std::bit_cast<std::uint32_t>(b.z);
    }

    glm::mat3 slopeAttackerFrame(float heading)
    {
        return surfaceFrame::tiltMatrix(kThirtyDegreeNormal) * glm::mat3(glm::rotate(glm::mat4(1.f), heading, simFrame::kUp));
    }
} // namespace
}

TEST_CASE("GroundAlignedHitRouting.StunWritesAZeroDirection", "[DAttack]")
{
    using namespace groundAlignedHitRoutingTests;
    {
        Rig rig;
        rig.setPositions(glm::vec3(0.f), glm::vec3(1.f, 0.f, -1.f));
        rig.setAim(0.3f, glm::vec3(0.f, 1.f, 0.f));
        rig.raiseMelee(dAttackDirection::kForwardSequenceId, slopeAttackerFrame(0.4f) * glm::vec3(0.f, -1.f, -0.5f));
        const brawlerHitRouting::derivedState::InboundHit& slice = rig.route();
        CHECK(slice.wasHitThisTick);
        CHECK(slice.reactionKind == HitReactionKind::Stun);
        CHECK(sameBits(slice.hitDirectionWorld, glm::vec3(0.f)));
        CHECK(sameBits(slice.hitDirectionXY, glm::vec2(0.f)));
    }
    {
        Rig rig;
        rig.staticData.m_radial.m_hitReactions[dAttackDirection::kForwardSequenceId].directionSource = HitDirectionSource::AuthoredInSwingFrame;
        rig.staticData.m_radial.m_hitReactions[dAttackDirection::kForwardSequenceId].authoredDirection = glm::normalize(simFrame::kForward + simFrame::kUp);
        rig.setPositions(glm::vec3(0.f), glm::vec3(1.f, 0.f, -1.f));
        rig.raiseMelee(dAttackDirection::kForwardSequenceId, glm::vec3(0.6f, 0.f, -1.7f));
        const brawlerHitRouting::derivedState::InboundHit& slice = rig.route();
        CHECK(slice.reactionKind == HitReactionKind::Stun);
        CHECK(sameBits(slice.hitDirectionWorld, glm::vec3(0.f)));
    }
    {
        Rig rig;
        rig.setPositions(glm::vec3(0.f), glm::vec3(1.f, 0.f, -1.f));
        rig.raiseProjectile(glm::normalize(glm::vec3(0.3f, 0.5f, -0.8f)), false);
        const brawlerHitRouting::derivedState::InboundHit& slice = rig.route();
        CHECK(slice.wasHitThisTick);
        CHECK(slice.reactionKind == HitReactionKind::Stun);
        CHECK(sameBits(slice.hitDirectionWorld, glm::vec3(0.f)));
    }
}

#endif
