#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/CoreGoldenFields-rationale.md

#include "GoldenTraceFormat.h"
#include "GoldenTraceScene.h"

#include "OGBrawler/Attack/HitRoutingDerivedState.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/BrawlerRingoutScoreSystem.h"
#include "OGBrawler/BrawlerRingoutSimulation.h"
#include "OGBrawler/Guard/DAttackGuardSimulation.h"
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
#include "OGBrawler/SimulatableBrawler.h"

#include <cstdint>
#include <string>

namespace goldenTraceCore
{

struct CoreGoldenFields
{
    template <class SceneT>
    static void record(const SceneT& scene, goldenTrace::Recorder& recorder, const std::string& prefix, unsigned int id)
    {
        const SimulatableBrawler& brawler = scene.storage.template get<SimulatableBrawler>(id);
        const auto& state = brawler.getAllState().getState();
        const auto& derived = brawler.getAllState().getDerivedState();

        goldenTraceScene::recordBodiesOf<dAttackGuardSimulation::SubSimulation>(recorder, prefix, state);
        goldenTraceScene::recordBodiesOf<brawlerMovementSimulation::SubSimulation>(recorder, prefix, state);

        const auto& movement = state.get<brawlerMovementSimulation::State>();
        recorder.position(prefix + "movement.velocity", movement.velocity);
        recorder.planar(prefix + "movement.committedStepDir", movement.committedStepDir);
        recorder.exact(prefix + "movement.flags", movement.flags);

        const auto& machine = state.get<dAttackMachineSimulation::State>();
        recorder.exact(prefix + "machine.currentState", static_cast<uint32_t>(machine.m_currentState));
        recorder.exact(prefix + "machine.activeAttackSequence", machine.m_activeAttackSequence);

        const auto& ringout = state.get<brawlerRingout::State>();
        recorder.exact(prefix + "ringout.flags", ringout.flags);
        recorder.exact(prefix + "ringout.respawnAtTick", ringout.respawnAtTick);
        recorder.exact(prefix + "ringout.score", scene.systems.template get<brawlerRingout::ScoreSystem>().scoreOf(id));

        const auto& inbound = derived.get<brawlerHitRouting::derivedState::InboundHit>();
        recorder.exact(prefix + "hit.inboundHit", inbound.wasHitThisTick ? 1u : 0u);
        recorder.exact(prefix + "hit.inboundGuardBlocked", inbound.wasGuardBlockedThisTick ? 1u : 0u);
        recorder.planar(prefix + "hit.inboundDirection", inbound.hitDirectionXY);
    }
};

} // namespace goldenTraceCore
