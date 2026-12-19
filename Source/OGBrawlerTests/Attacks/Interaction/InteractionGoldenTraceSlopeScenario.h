#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/InteractionGoldenTraceSlopeScenario-rationale.md

#include <cstdint>
#include <optional>
#include <span>

#include "glm/vec2.hpp"
#include "glm/vec3.hpp"

#include "../../GoldenTrace/GoldenTraceScenario.h"
#include "../../GoldenTrace/GoldenTraceScene.h"
#include "../../GoldenTrace/GoldenTraceSlopeScenario.h"

#include "OGSimulation/OGAssert.h"
#include "OGSimulation/StaticGeometry.h"
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"

namespace goldenTraceSlopeScenario
{

using goldenTraceScenario::kGuardOffsetCos;
using goldenTraceScenario::kGuardOffsetSin;

inline constexpr glm::vec3 kTowardUpSlope{ 0.f, 0.f, -1.f };
inline constexpr glm::vec3 kTowardDownSlope{ 0.f, 0.f, 1.f };
inline constexpr glm::vec3 kTowardMinusX{ -1.f, 0.f, 0.f };
inline constexpr glm::vec3 kCGuardBlocksRightSwing{ kGuardOffsetSin, 0.f, -kGuardOffsetCos };
inline constexpr glm::vec3 kCGuardBlocksLeftSwing{ -kGuardOffsetSin, 0.f, -kGuardOffsetCos };

constexpr InputRow guard(unsigned int id, uint32_t firstTick, uint32_t lastTick, const glm::vec3& aim)
{
    return InputRow{ id, firstTick, lastTick, aim, kStill, 0.f, 0.f, false, false, 0u, true };
}

constexpr InputRow shoot(unsigned int id, uint32_t tick, const glm::vec3& aim)
{
    return InputRow{ id, tick, tick, aim, kStill, 0.f, 0.f, false, false, inputSequence::kHadoukenActionId };
}

inline constexpr InputRow kInputScript[] = {
    still(kCharacterA, 1u, actionTick(1u) - 1u, kTowardUpSlope),
    swing(kCharacterA, actionTick(1u), kTowardUpSlope, Swing::Right),
    still(kCharacterA, actionTick(1u) + 1u, slotStart(2u) - 1u, kTowardUpSlope),
    still(kCharacterA, slotStart(2u), actionTick(2u) - 1u, kTowardDownSlope),
    swing(kCharacterA, actionTick(2u), kTowardDownSlope, Swing::Right),
    still(kCharacterA, actionTick(2u) + 1u, slotStart(3u) - 1u, kTowardDownSlope),
    still(kCharacterA, slotStart(3u), actionTick(3u) - 1u, kTowardMinusX),
    swing(kCharacterA, actionTick(3u), kTowardMinusX, Swing::Left),
    still(kCharacterA, actionTick(3u) + 1u, slotStart(4u) - 1u, kTowardMinusX),
    still(kCharacterA, slotStart(4u), actionTick(4u) - 1u, kTowardPlusX),
    swing(kCharacterA, actionTick(4u), kTowardPlusX, Swing::Left),
    still(kCharacterA, actionTick(4u) + 1u, slotStart(5u) - 1u, kTowardPlusX),
    still(kCharacterA, slotStart(5u), actionTick(5u) - 1u, kTowardUpSlope),
    swing(kCharacterA, actionTick(5u), kTowardUpSlope, Swing::Overhead),
    still(kCharacterA, actionTick(5u) + 1u, slotStart(6u) - 1u, kTowardUpSlope),
    still(kCharacterA, slotStart(6u), actionTick(6u) - 1u, kTowardDownSlope),
    swing(kCharacterA, actionTick(6u), kTowardDownSlope, Swing::Right),
    still(kCharacterA, actionTick(6u) + 1u, actionTick(7u) - 1u, kTowardDownSlope),
    swing(kCharacterA, actionTick(7u), kTowardDownSlope, Swing::Left),
    still(kCharacterA, actionTick(7u) + 1u, actionTick(9u) - 1u, kTowardDownSlope),
    shoot(kCharacterA, actionTick(9u), kTowardDownSlope),
    still(kCharacterA, actionTick(9u) + 1u, kCreaseWalkFirstTick - 1u, kTowardDownSlope),
    walk(kCharacterA, kCreaseWalkFirstTick, kCreaseWalkLastTick, kTowardDownSlope),
    still(kCharacterA, kCreaseWalkLastTick + 1u, kCreaseSwingTick - 1u, kTowardDownSlope),
    swing(kCharacterA, kCreaseSwingTick, kTowardDownSlope, Swing::Right),
    still(kCharacterA, kCreaseSwingTick + 1u, kScenarioTicks, kTowardDownSlope),

    still(kCharacterB, 1u, slotStart(5u) - 1u, kTowardDownSlope),
    guard(kCharacterB, slotStart(5u), slotStart(6u) - 1u, kTowardDownSlope),
    still(kCharacterB, slotStart(6u), actionTick(8u) - 1u, kTowardDownSlope),
    shoot(kCharacterB, actionTick(8u), kTowardDownSlope),
    still(kCharacterB, actionTick(8u) + 1u, kScenarioTicks, kTowardDownSlope),

    still(kCharacterC, 1u, slotStart(6u) - 1u, kTowardUpSlope),
    guard(kCharacterC, slotStart(6u), slotStart(7u) - 1u, kCGuardBlocksRightSwing),
    guard(kCharacterC, slotStart(7u), slotStart(8u) - 1u, kCGuardBlocksLeftSwing),
    still(kCharacterC, slotStart(8u), slotStart(9u) - 1u, kTowardUpSlope),
    guard(kCharacterC, slotStart(9u), slotStart(10u) - 1u, kTowardUpSlope),
    still(kCharacterC, slotStart(10u), actionTick(10u) - 1u, kTowardDownSlope),
    swing(kCharacterC, actionTick(10u), kTowardDownSlope, Swing::Overhead),
    still(kCharacterC, actionTick(10u) + 1u, kScenarioTicks, kTowardDownSlope),

    still(kCharacterD, 1u, kScenarioTicks, kTowardPlusX),
    still(kCharacterE, 1u, kScenarioTicks, kTowardMinusX),

    still(kCharacterF, 1u, actionTick(1u) - 1u, kLowerFToG),
    swing(kCharacterF, actionTick(1u), kLowerFToG, Swing::Left),
    still(kCharacterF, actionTick(1u) + 1u, actionTick(2u) - 1u, kLowerFToG),
    swing(kCharacterF, actionTick(2u), kLowerFToG, Swing::Right),
    still(kCharacterF, actionTick(2u) + 1u, slotStart(5u) - 1u, kLowerFToG),
    still(kCharacterF, slotStart(5u), actionTick(5u) - 1u, kUpperFToG),
    swing(kCharacterF, actionTick(5u), kUpperFToG, Swing::Left),
    still(kCharacterF, actionTick(5u) + 1u, actionTick(6u) - 1u, kUpperFToG),
    swing(kCharacterF, actionTick(6u), kUpperFToG, Swing::Right),
    still(kCharacterF, actionTick(6u) + 1u, kScenarioTicks, kUpperFToG),

    still(kCharacterG, 1u, actionTick(3u) - 1u, kLowerGToF),
    swing(kCharacterG, actionTick(3u), kLowerGToF, Swing::Right),
    still(kCharacterG, actionTick(3u) + 1u, actionTick(4u) - 1u, kLowerGToF),
    swing(kCharacterG, actionTick(4u), kLowerGToF, Swing::Left),
    still(kCharacterG, actionTick(4u) + 1u, slotStart(5u) - 1u, kLowerGToF),
    still(kCharacterG, slotStart(5u), actionTick(7u) - 1u, kUpperGToF),
    swing(kCharacterG, actionTick(7u), kUpperGToF, Swing::Right),
    still(kCharacterG, actionTick(7u) + 1u, actionTick(8u) - 1u, kUpperGToF),
    swing(kCharacterG, actionTick(8u), kUpperGToF, Swing::Left),
    still(kCharacterG, actionTick(8u) + 1u, kScenarioTicks, kUpperGToF),
};

inline std::optional<InputRow> scriptRowAt(unsigned int characterId, uint32_t tick)
{
    std::optional<InputRow> found;
    for (const InputRow& row : kInputScript)
    {
        if (row.characterId == characterId && tick >= row.firstTick && tick <= row.lastTick)
        {
            OG_CHECK(!found.has_value(), "goldenTraceSlopeScenario::scriptRowAt: two input rows cover the same character and tick");
            found = row;
        }
    }
    return found;
}

inline simulatableBrawler::PlayerInput inputAt(unsigned int characterId, uint32_t tick)
{
    const std::optional<InputRow> row = scriptRowAt(characterId, tick);
    OG_CHECK(row.has_value(), "goldenTraceSlopeScenario::inputAt: every character needs an input row on every scenario tick");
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

struct Scenario
{
    static constexpr const char* kGenerator = "BrawlerJoltSlopeGoldenTrace.Record";
    static constexpr float kDtSeconds = goldenTraceSlopeScenario::kDtSeconds;
    static constexpr uint32_t kScenarioTicks = goldenTraceSlopeScenario::kScenarioTicks;

    static bool isSampleTick(uint32_t tick) { return goldenTraceSlopeScenario::isSampleTick(tick); }
    static StaticWorldDescription statics() { return slopeStatics(); }
    static simulatableBrawler::StaticData staticData(float gravityScale) { return slopeStaticData(gravityScale); }
    static simulatableBrawler::PlayerInput inputAt(unsigned int characterId, uint32_t tick)
    {
        return goldenTraceSlopeScenario::inputAt(characterId, tick);
    }
    static std::span<const goldenTraceScene::Character> characters() { return kCharacters; }
    static std::span<const goldenTraceScene::SpawnPoint> spawnTable() { return kSpawnTable; }
    static std::span<const goldenTraceScene::Teleport> teleports() { return kTeleports; }
};

static_assert(goldenTraceScene::Scenario<Scenario>, "the slope scenario provides everything goldenTraceScene::Scene reads");

} // namespace goldenTraceSlopeScenario
