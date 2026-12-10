#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/RadialGoldenFields-rationale.md

#include "../../GoldenTrace/GoldenTraceFormat.h"
#include "../../GoldenTrace/GoldenTraceScene.h"

#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/SimulatableBrawler.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace radialGolden
{

struct RadialGoldenFields
{
    struct Log
    {
        uint32_t meleeHits = 0;
        uint32_t lastMeleeHitTick = 0;
        uint32_t lastMeleeTarget = 0;
        uint32_t guardBlocks = 0;
        uint32_t lastGuardBlockTick = 0;
    };

    template <class SceneT>
    static void note(const SceneT& scene, Log& log, unsigned int id, uint32_t tick)
    {
        const SimulatableBrawler& brawler = scene.storage.template get<SimulatableBrawler>(id);
        const auto& derived = brawler.getAllState().getDerivedState();
        const auto& radialDerived = derived.get<dAttackRadialSimulation::DerivedState>();
        for (const auto& hit : radialDerived.getHitsThisTick())
        {
            ++log.meleeHits;
            log.lastMeleeHitTick = tick;
            log.lastMeleeTarget = static_cast<uint32_t>(hit.targetId);
        }
        if (radialDerived.getGuardBlockedThisTick())
        {
            ++log.guardBlocks;
            log.lastGuardBlockTick = tick;
        }
    }

    template <class SceneT>
    static void record(const SceneT& scene, goldenTrace::Recorder& recorder, const std::string& prefix, unsigned int id)
    {
        const SimulatableBrawler& brawler = scene.storage.template get<SimulatableBrawler>(id);
        const auto& state = brawler.getAllState().getState();

        goldenTraceScene::recordBodiesOf<dAttackRadialSimulation::SubSimulation>(recorder, prefix, state);

        const auto& radialIc = state.get<dAttackRadialSimulation::InitialConditions>();
        const auto& radial = state.get<dAttackRadialSimulation::State>();
        recorder.scalar(prefix + "radial.initialAimAngle", radialIc.initialAimAngle);
        recorder.axial(prefix + "radial.initialAimRotationAxis", radialIc.initialAimRotationAxis);
        recorder.exact(prefix + "radial.activeAttackSequence", radialIc.activeAttackSequence);
        recorder.exact(prefix + "radial.currenSequenceId", radial.currenSequenceId);
        for (std::size_t index = 0; index < radial.hitTargets.size(); ++index)
            recorder.exact(prefix + "radial.hitTargets" + std::to_string(index), static_cast<uint32_t>(radial.hitTargets[index]));

        const auto& log = scene.template logOf<RadialGoldenFields>(id);
        recorder.exact(prefix + "hit.meleeHits", log.meleeHits);
        recorder.exact(prefix + "hit.lastMeleeHitTick", log.lastMeleeHitTick);
        recorder.exact(prefix + "hit.lastMeleeTarget", log.lastMeleeTarget);
        recorder.exact(prefix + "hit.guardBlocks", log.guardBlocks);
        recorder.exact(prefix + "hit.lastGuardBlockTick", log.lastGuardBlockTick);
    }
};

} // namespace radialGolden
