// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

#include "OGBrawler/Attack/BrawlerHitRoutingSystem.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
#include "OGBrawler/Attack/HitTargets.h"
#include "OGBrawler/Attacks/Projectile/ProjectileHitDetectionSystem.h"
#include "OGBrawler/Attacks/Projectile/ProjectileHitReport.h"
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

#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SimulationObjectStorage.h"
#include "OGSimulation/SimulationSerialization.h"
#include "OGSimulation/SimulationTimeContext.h"
#include "OGSimulation/StorageView.h"
#include "OGSimulation/SurfaceFrame.h"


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
            auto sorted = makeSystemView<brawlerProjectile::HitDetectionPreIntegrate>(storage).of<SimulatableBrawler>().sortedById();
            const brawlerAttack::HitTargets targets(sorted);
            for (auto& attacker : sorted)
                brawlerProjectile::reportHits(attacker, targets, staticData,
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

    glm::vec2 todayNormalisedXY(const glm::vec3& v, const glm::vec2& fallback)
    {
        const glm::vec2 xy = simFrame::planar(v);
        const float lengthSq = glm::dot(xy, xy);
        return lengthSq > 0.f ? xy * (1.f / glm::sqrt(lengthSq)) : fallback;
    }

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

    float maxAbsDifference(const glm::vec3& a, const glm::vec3& b)
    {
        const glm::vec3 d = glm::abs(a - b);
        return glm::max(d.x, glm::max(d.y, d.z));
    }

    glm::mat3 slopeAttackerFrame(float heading)
    {
        return surfaceFrame::tiltMatrix(kThirtyDegreeNormal) * glm::mat3(glm::rotate(glm::mat4(1.f), heading, simFrame::kUp));
    }
} // namespace
}

TEST_CASE("GroundAlignedHitRouting.ProjectileOnFlinchKnockbackWritesTheSpawnDirection", "[DAttack]")
{
    using namespace groundAlignedHitRoutingTests;
    const glm::vec3 spawnDirs[] = {
        glm::normalize(glm::vec3(0.3f, 0.5f, -0.8f)),
        slopeAttackerFrame(2.2f) * simFrame::kForward,
        simFrame::withHeight(glm::vec3(0.f), 1.f),
    };
    for (const glm::vec3& spawnDir : spawnDirs)
    {
        Rig rig;
        rig.setPositions(glm::vec3(0.f), glm::vec3(1.f, 0.f, -1.f));
        rig.raiseProjectile(spawnDir, true);
        const brawlerHitRouting::derivedState::InboundHit& slice = rig.route();
        INFO("spawnDir " << spawnDir.x << ", " << spawnDir.y << ", " << spawnDir.z
            << ": |world - spawnDir| = " << maxAbsDifference(slice.hitDirectionWorld, spawnDir));
        CHECK(slice.reactionKind == HitReactionKind::Knockback);
        CHECK(maxAbsDifference(slice.hitDirectionWorld, spawnDir) <= 1.e-6f);
        CHECK(sameBits(slice.hitDirectionXY, todayNormalisedXY(spawnDir, glm::vec2(1.f, 0.f))));
    }
    {
        Rig rig;
        rig.setPositions(glm::vec3(0.f), glm::vec3(1.f, 0.f, -1.f));
        rig.raiseProjectile(glm::vec3(0.f), true);
        const brawlerHitRouting::derivedState::InboundHit& slice = rig.route();
        CHECK(sameBits(slice.hitDirectionXY, glm::vec2(1.f, 0.f)));
        CHECK(sameBits(slice.hitDirectionWorld, simFrame::compose(glm::vec2(1.f, 0.f), 0.f)));
    }
}

#endif
