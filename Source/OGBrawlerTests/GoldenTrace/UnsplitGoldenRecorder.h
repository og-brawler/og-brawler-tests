#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/UnsplitGoldenRecorder-rationale.md

#include "GoldenTraceFormat.h"
#include "GoldenTraceScene.h"

#include <cstdint>
#include <string>
#include <type_traits>

namespace goldenTraceUnsplit
{

using goldenTraceScene::DetectionLog;

struct UnsplitRecorder
{
    template <class SceneT>
    static void record(const SceneT& scene, goldenTrace::Recorder& recorder, const std::string& prefix, unsigned int id)
    {
        const SimulatableBrawler& brawler = scene.storage.template get<SimulatableBrawler>(id);
        const auto& state = brawler.getAllState().getState();
        const auto& derived = brawler.getAllState().getDerivedState();

        uint32_t declarationIndex = 0;
        brawler.getPhysicsComposite().forEach([&](const auto& decl)
        {
            using D = std::decay_t<decltype(decl)>;
            const PhysicsBodyState body = static_cast<PhysicsBodyState>(D::bodyStateOf(state.template get<typename D::StateType>()));
            const std::string field = prefix + "body" + std::to_string(declarationIndex++) + "." + D::name;
            recorder.position(field + ".position", body.position);
            recorder.rotation(field + ".rotation", body.rotation);
            recorder.position(field + ".linearVelocity", body.linearVelocity);
            recorder.axial(field + ".angularVelocity", body.angularVelocity);
        });

        const auto& movement = state.get<brawlerMovementSimulation::State>();
        recorder.position(prefix + "movement.velocity", movement.velocity);
        recorder.planar(prefix + "movement.committedStepDir", movement.committedStepDir);
        recorder.exact(prefix + "movement.flags", movement.flags);

        const auto& radialIc = state.get<dAttackRadialSimulation::InitialConditions>();
        const auto& radial = state.get<dAttackRadialSimulation::State>();
        recorder.scalar(prefix + "radial.initialAimAngle", radialIc.initialAimAngle);
        recorder.axial(prefix + "radial.initialAimRotationAxis", radialIc.initialAimRotationAxis);
        recorder.exact(prefix + "radial.activeAttackSequence", radialIc.activeAttackSequence);
        recorder.exact(prefix + "radial.currenSequenceId", radial.currenSequenceId);
        for (std::size_t index = 0; index < radial.hitTargets.size(); ++index)
            recorder.exact(prefix + "radial.hitTargets" + std::to_string(index), static_cast<uint32_t>(radial.hitTargets[index]));

        const auto& machine = state.get<dAttackMachineSimulation::State>();
        recorder.exact(prefix + "machine.currentState", static_cast<uint32_t>(machine.m_currentState));
        recorder.exact(prefix + "machine.activeAttackSequence", machine.m_activeAttackSequence);

        const auto& projectiles = state.get<brawlerProjectileSimulation::State>();
        for (std::size_t slot = 0; slot < projectiles.slots.size(); ++slot)
        {
            const std::string field = prefix + "projectile.slot" + std::to_string(slot);
            recorder.exact(field + ".spawnTick", projectiles.slots[slot].spawnTick);
            recorder.exact(field + ".endTick", projectiles.slots[slot].endTick);
            recorder.exact(field + ".endReason", projectiles.slots[slot].endReason);
        }

        const auto& ringout = state.get<brawlerRingout::State>();
        recorder.exact(prefix + "ringout.flags", ringout.flags);
        recorder.exact(prefix + "ringout.respawnAtTick", ringout.respawnAtTick);
        recorder.exact(prefix + "ringout.score", scene.systems.template get<brawlerRingout::ScoreSystem>().scoreOf(id));

        const DetectionLog& log = scene.detections.at(id);
        recorder.exact(prefix + "hit.meleeHits", log.meleeHits);
        recorder.exact(prefix + "hit.lastMeleeHitTick", log.lastMeleeHitTick);
        recorder.exact(prefix + "hit.lastMeleeTarget", log.lastMeleeTarget);
        recorder.exact(prefix + "hit.guardBlocks", log.guardBlocks);
        recorder.exact(prefix + "hit.lastGuardBlockTick", log.lastGuardBlockTick);
        recorder.exact(prefix + "hit.projectileHits", log.projectileHits);
        recorder.exact(prefix + "hit.projectileBlocks", log.projectileBlocks);
        recorder.exact(prefix + "hit.lastProjectileTick", log.lastProjectileTick);
        recorder.exact(prefix + "hit.lastProjectileTarget", log.lastProjectileTarget);
        const auto& inbound = derived.get<brawlerInboundHit::DerivedState>();
        recorder.exact(prefix + "hit.inboundHit", inbound.wasHitThisTick ? 1u : 0u);
        recorder.exact(prefix + "hit.inboundGuardBlocked", inbound.wasGuardBlockedThisTick ? 1u : 0u);
        recorder.planar(prefix + "hit.inboundDirection", inbound.hitDirectionXY);
    }
};

} // namespace goldenTraceUnsplit
