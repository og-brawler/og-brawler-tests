#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/InteractionGoldenTraceScenario-rationale.md

#include <cstdint>
#include <optional>

#include "glm/vec2.hpp"
#include "glm/vec3.hpp"

#include "../../GoldenTrace/GoldenTraceScenario.h"

#include "OGSimulation/OGAssert.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"

namespace goldenTraceScenario
{

inline constexpr uint32_t kRightSwingTick = 40u;
inline constexpr uint32_t kLeftSwingTick = 90u;
inline constexpr uint32_t kKnockbackSwingTick = 140u;
inline constexpr uint32_t kWalkFirstTick = 185u;
inline constexpr uint32_t kWalkLastTick = 334u;
inline constexpr uint32_t kOverheadTick = 390u;
inline constexpr uint32_t kBlockedProjectileTick = 462u;
inline constexpr uint32_t kSecondOverheadTick = 518u;
inline constexpr uint32_t kHitProjectileTick = 522u;

inline constexpr InputRow kInputScript[] = {
    { kCharacterA, 1u, kRightSwingTick - 1u, kTowardB, kStill },
    { kCharacterA, kRightSwingTick, kRightSwingTick, kTowardB, kAlongTheArena, 1.f, 0.f, true },
    { kCharacterA, kRightSwingTick + 1u, kLeftSwingTick - 1u, kTowardB, kStill },
    { kCharacterA, kLeftSwingTick, kLeftSwingTick, kTowardB, kBackAlongTheArena, -1.f, 0.f, true },
    { kCharacterA, kLeftSwingTick + 1u, kKnockbackSwingTick - 1u, kTowardB, kStill },
    { kCharacterA, kKnockbackSwingTick, kKnockbackSwingTick, kTowardB, kAlongTheArena, 1.f, 0.f, true },
    { kCharacterA, kKnockbackSwingTick + 1u, kWalkFirstTick - 1u, kTowardB, kStill },
    { kCharacterA, kWalkFirstTick, kWalkLastTick, kAlongTheArena, kAlongTheArena, 0.f, 1.f },
    { kCharacterA, kWalkLastTick + 1u, kOverheadTick - 1u, kTowardB, kStill },
    { kCharacterA, kOverheadTick, kOverheadTick, kTowardB, kStill, 0.f, 0.f, true },
    { kCharacterA, kOverheadTick + 1u, kBlockedProjectileTick - 3u, kTowardB, kStill },
    { kCharacterA, kBlockedProjectileTick - 2u, kBlockedProjectileTick + 20u, kTowardB, kStill, 0.f, 0.f, false, false, 0u, true },
    { kCharacterA, kBlockedProjectileTick + 21u, kSecondOverheadTick - 1u, kTowardB, kStill },
    { kCharacterA, kSecondOverheadTick, kSecondOverheadTick, kTowardB, kStill, 0.f, 0.f, true },
    { kCharacterA, kSecondOverheadTick + 1u, kScenarioTicks, kTowardB, kStill },

    { kCharacterB, 1u, kRightSwingTick - 6u, kTowardA, kStill },
    { kCharacterB, kRightSwingTick - 5u, kLeftSwingTick - 6u, kGuardBlocksRightSwing, kStill, 0.f, 0.f, false, false, 0u, true },
    { kCharacterB, kLeftSwingTick - 5u, kKnockbackSwingTick - 6u, kGuardBlocksLeftSwing, kStill, 0.f, 0.f, false, false, 0u, true },
    { kCharacterB, kKnockbackSwingTick - 5u, kOverheadTick + 60u, kTowardB, kStill },
    { kCharacterB, kOverheadTick + 61u, kBlockedProjectileTick - 1u, kTowardA, kStill },
    { kCharacterB, kBlockedProjectileTick, kBlockedProjectileTick, kTowardA, kStill, 0.f, 0.f, false, false,
        inputSequence::kHadoukenActionId },
    { kCharacterB, kBlockedProjectileTick + 1u, kHitProjectileTick - 1u, kTowardA, kStill },
    { kCharacterB, kHitProjectileTick, kHitProjectileTick, kTowardA, kStill, 0.f, 0.f, false, false,
        inputSequence::kHadoukenActionId },
    { kCharacterB, kHitProjectileTick + 1u, kScenarioTicks, kTowardA, kStill },
};

inline std::optional<InputRow> scriptRowAt(unsigned int characterId, uint32_t tick)
{
    std::optional<InputRow> found;
    for (const InputRow& row : kInputScript)
    {
        if (row.characterId == characterId && tick >= row.firstTick && tick <= row.lastTick)
        {
            OG_CHECK(!found.has_value(), "goldenTraceScenario::scriptRowAt: two input rows cover the same character and tick");
            found = row;
        }
    }
    return found;
}

inline simulatableBrawler::PlayerInput inputAt(unsigned int characterId, uint32_t tick)
{
    const std::optional<InputRow> row = scriptRowAt(characterId, tick);
    OG_CHECK(row.has_value(), "goldenTraceScenario::inputAt: every character needs an input row on every scenario tick");
    simulatableBrawler::PlayerInput input = simulatableBrawler::getZeroPlayerInput();
    input.aimDirection = row->aim;
    input.attackLeft = row->attackLeft;
    input.attackRight = row->attackRight;
    input.moveStick = glm::vec2(row->stickX, row->stickY);
    input.moveDirectionWorld = row->move;
    input.triggeredActionId = row->actionId;
    input.flags = row->holdGuard ? brawlerMovementSimulation::kInputFlagHoldGuard : uint8_t(0u);
    return input;
}

} // namespace goldenTraceScenario
