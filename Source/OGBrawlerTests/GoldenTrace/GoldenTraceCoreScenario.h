#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/GoldenTraceCoreScenario-rationale.md

#include <cstdint>
#include <span>

#include "GoldenTraceReferenceScene.h"
#include "GoldenTraceScenario.h"
#include "GoldenTraceScene.h"

namespace goldenTraceCoreScenario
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

inline constexpr uint32_t kSceneTicks = 440u;
inline constexpr uint32_t kGuardStartTick = 20u;
inline constexpr uint32_t kGuardEndTick = 120u;
inline constexpr uint32_t kWalkStartTick = 30u;
inline constexpr uint32_t kWalkEndTick = 200u;
inline constexpr uint32_t kRunOffStartTick = 121u;
inline constexpr uint32_t kRunOffEndTick = 260u;

inline constexpr ScriptRow kScript[] = {
    { kCharacterA, 1u, kWalkStartTick - 1u, kTowardB, kStill },
    { kCharacterA, kWalkStartTick, kWalkEndTick, kAlongTheArena, kAlongTheArena },
    { kCharacterA, kWalkEndTick + 1u, kSceneTicks, kTowardB, kStill },
    { kCharacterB, 1u, kGuardStartTick - 1u, kTowardA, kStill },
    { kCharacterB, kGuardStartTick, kGuardEndTick, kTowardA, kStill, false, false, true },
    { kCharacterB, kRunOffStartTick, kRunOffEndTick, kTowardB, kTowardB },
    { kCharacterB, kRunOffEndTick + 1u, kSceneTicks, kTowardA, kStill },
};

inline constexpr goldenTraceScene::Character kCharacters[] = { { kCharacterA, kSlotA, "A.", kSpawnA },
    { kCharacterB, kSlotB, "B.", kSpawnB } };
inline constexpr goldenTraceScene::SpawnPoint kSpawnTable[] = { { kSlotA, kSpawnA }, { kSlotB, kRespawnB } };

struct Scenario
{
    static constexpr const char* kGenerator = "BrawlerJoltCoreGoldenTrace.Record";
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

static_assert(goldenTraceScene::Scenario<Scenario>, "the core scene provides everything goldenTraceScene::Scene reads");

} // namespace goldenTraceCoreScenario
