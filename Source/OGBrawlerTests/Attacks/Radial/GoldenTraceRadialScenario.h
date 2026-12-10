#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/GoldenTraceRadialScenario-rationale.md

#include <cstdint>
#include <span>

#include "../../GoldenTrace/GoldenTraceReferenceScene.h"
#include "../../GoldenTrace/GoldenTraceScenario.h"
#include "../../GoldenTrace/GoldenTraceScene.h"

namespace goldenTraceRadialScenario
{

using goldenTraceReferenceScene::ScriptRow;
using goldenTraceScenario::kCharacterA;
using goldenTraceScenario::kCharacterB;
using goldenTraceScenario::kSlotA;
using goldenTraceScenario::kSlotB;
using goldenTraceScenario::kSpawnA;
using goldenTraceScenario::kSpawnB;
using goldenTraceScenario::kRespawnB;
using goldenTraceScenario::kTowardA;
using goldenTraceScenario::kTowardB;
using goldenTraceScenario::kAlongTheArena;
using goldenTraceScenario::kBackAlongTheArena;
using goldenTraceScenario::kStill;
using goldenTraceScenario::kGuardBlocksLeftSwing;
using goldenTraceScenario::kGuardBlocksRightSwing;

inline constexpr uint32_t kSceneTicks = 400u;
inline constexpr uint32_t kBlockedRightSwingTick = 40u;
inline constexpr uint32_t kBlockedLeftSwingTick = 90u;
inline constexpr uint32_t kHittingForwardSwingTick = 140u;
inline constexpr uint32_t kChainOpeningTick = 260u;
inline constexpr uint32_t kChainFollowUpTick = 280u;
inline constexpr uint32_t kDualOpeningTick = 340u;
inline constexpr uint32_t kGuardRightStartTick = 35u;
inline constexpr uint32_t kGuardLeftStartTick = 85u;
inline constexpr uint32_t kGuardEndTick = 134u;

inline constexpr ScriptRow kScript[] = {
    { kCharacterA, 1u, kBlockedRightSwingTick - 1u, kTowardB, kStill },
    { kCharacterA, kBlockedRightSwingTick, kBlockedRightSwingTick, kTowardB, kAlongTheArena, true, false, false },
    { kCharacterA, kBlockedRightSwingTick + 1u, kBlockedLeftSwingTick - 1u, kTowardB, kStill },
    { kCharacterA, kBlockedLeftSwingTick, kBlockedLeftSwingTick, kTowardB, kBackAlongTheArena, true, false, false },
    { kCharacterA, kBlockedLeftSwingTick + 1u, kHittingForwardSwingTick - 1u, kTowardB, kStill },
    { kCharacterA, kHittingForwardSwingTick, kHittingForwardSwingTick, kTowardB, kStill, true, false, false },
    { kCharacterA, kHittingForwardSwingTick + 1u, kChainOpeningTick - 1u, kTowardB, kStill },
    { kCharacterA, kChainOpeningTick, kChainOpeningTick, kTowardA, kBackAlongTheArena, true, false, false },
    { kCharacterA, kChainOpeningTick + 1u, kChainFollowUpTick - 1u, kTowardA, kStill },
    { kCharacterA, kChainFollowUpTick, kChainFollowUpTick, kTowardA, kBackAlongTheArena, true, false, false },
    { kCharacterA, kChainFollowUpTick + 1u, kDualOpeningTick - 1u, kTowardA, kStill },
    { kCharacterA, kDualOpeningTick, kDualOpeningTick, kTowardA, kBackAlongTheArena, true, false, false },
    { kCharacterA, kDualOpeningTick + 1u, kDualOpeningTick + 1u, kTowardA, kBackAlongTheArena, true, true, false },
    { kCharacterA, kDualOpeningTick + 2u, kSceneTicks, kTowardA, kStill },
    { kCharacterB, 1u, kGuardRightStartTick - 1u, kTowardA, kStill },
    { kCharacterB, kGuardRightStartTick, kGuardLeftStartTick - 1u, kGuardBlocksRightSwing, kStill, false, false, true },
    { kCharacterB, kGuardLeftStartTick, kGuardEndTick, kGuardBlocksLeftSwing, kStill, false, false, true },
    { kCharacterB, kGuardEndTick + 1u, kSceneTicks, kTowardB, kStill },
};

inline constexpr goldenTraceScene::Character kCharacters[] = { { kCharacterA, kSlotA, "A.", kSpawnA },
    { kCharacterB, kSlotB, "B.", kSpawnB } };
inline constexpr goldenTraceScene::SpawnPoint kSpawnTable[] = { { kSlotA, kSpawnA }, { kSlotB, kRespawnB } };

struct Scenario
{
    static constexpr const char* kGenerator = "BrawlerJoltRadialGoldenTrace.Record";
    static constexpr float kDtSeconds = goldenTraceScenario::kDtSeconds;
    static constexpr uint32_t kScenarioTicks = kSceneTicks;

    static bool isSampleTick(uint32_t tick) { return goldenTraceScenario::isSampleTick(tick); }
    static StaticWorldDescription statics() { return goldenTraceScenario::arenaStatics(); }
    static simulatableBrawler::StaticData staticData(float gravityScale) { return goldenTraceScenario::scenarioStaticData(gravityScale); }
    static simulatableBrawler::PlayerInput inputAt(unsigned int characterId, uint32_t tick)
    {
        return goldenTraceReferenceScene::scriptedInputAt(kScript, characterId, tick);
    }
    static std::span<const goldenTraceScene::Character> characters() { return kCharacters; }
    static std::span<const goldenTraceScene::SpawnPoint> spawnTable() { return kSpawnTable; }
    static std::span<const goldenTraceScene::Teleport> teleports() { return {}; }
};

static_assert(goldenTraceScene::Scenario<Scenario>, "the radial scene provides everything goldenTraceScene::Scene reads");

} // namespace goldenTraceRadialScenario
