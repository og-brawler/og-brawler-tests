#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/ProjectileGoldenFields-rationale.md

#include "../../GoldenTrace/GoldenTraceFormat.h"
#include "../../GoldenTrace/GoldenTraceScene.h"

#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/SimulatableBrawler.h"

#include <cstddef>
#include <string>

namespace projectileGolden
{

struct ProjectileGoldenFields
{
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

        const auto& log = scene.detections.at(id);
        recorder.exact(prefix + "hit.projectileHits", log.projectileHits);
        recorder.exact(prefix + "hit.projectileBlocks", log.projectileBlocks);
        recorder.exact(prefix + "hit.lastProjectileTick", log.lastProjectileTick);
        recorder.exact(prefix + "hit.lastProjectileTarget", log.lastProjectileTarget);
    }
};

} // namespace projectileGolden
