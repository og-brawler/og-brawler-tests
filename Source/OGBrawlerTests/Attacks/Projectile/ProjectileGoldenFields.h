#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/ProjectileGoldenFields-rationale.md

#include "../../GoldenTrace/GoldenTraceFormat.h"
#include "../../GoldenTrace/GoldenTraceScene.h"

#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/SimulatableBrawler.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace projectileGolden
{

struct ProjectileGoldenFields
{
    struct Log
    {
        uint32_t projectileHits = 0;
        uint32_t projectileBlocks = 0;
        uint32_t lastProjectileTick = 0;
        uint32_t lastProjectileTarget = 0;
    };

    template <class SceneT>
    static void note(const SceneT& scene, Log& log, unsigned int id, uint32_t tick)
    {
        const SimulatableBrawler& brawler = scene.storage.template get<SimulatableBrawler>(id);
        const auto& derived = brawler.getAllState().getDerivedState();
        for (const auto& detected : derived.get<brawlerProjectileSimulation::DerivedState>().detectedThisTick)
        {
            const bool hit = detected.outcome == brawlerProjectileSimulation::SlotOutcome::Hit;
            const bool blocked = detected.outcome == brawlerProjectileSimulation::SlotOutcome::BlockedByGuard;
            if (!hit && !blocked)
                continue;
            log.projectileHits += hit ? 1u : 0u;
            log.projectileBlocks += blocked ? 1u : 0u;
            log.lastProjectileTick = tick;
            log.lastProjectileTarget = scene.characterIdOfRoot(detected.struckRootBodyId);
        }
    }

    template <class SceneT>
    static void record(const SceneT& scene, goldenTrace::Recorder& recorder, const std::string& prefix, unsigned int id)
    {
        const SimulatableBrawler& brawler = scene.storage.template get<SimulatableBrawler>(id);
        const auto& state = brawler.getAllState().getState();

        goldenTraceScene::recordBodiesOf<brawlerProjectileSimulation::SubSimulation>(recorder, prefix, state);

        const auto& projectiles = state.get<brawlerProjectileSimulation::State>();
        for (std::size_t slot = 0; slot < projectiles.slots.size(); ++slot)
        {
            const std::string field = prefix + "projectile.slot" + std::to_string(slot);
            recorder.exact(field + ".spawnTick", projectiles.slots[slot].spawnTick);
            recorder.exact(field + ".endTick", projectiles.slots[slot].endTick);
            recorder.exact(field + ".endReason", projectiles.slots[slot].endReason);
        }

        const auto& log = scene.template logOf<ProjectileGoldenFields>(id);
        recorder.exact(prefix + "hit.projectileHits", log.projectileHits);
        recorder.exact(prefix + "hit.projectileBlocks", log.projectileBlocks);
        recorder.exact(prefix + "hit.lastProjectileTick", log.lastProjectileTick);
        recorder.exact(prefix + "hit.lastProjectileTarget", log.lastProjectileTarget);
    }
};

} // namespace projectileGolden
