#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/GoldenTraceProjectileScenario-rationale.md

#include <cstdint>
#include <span>

#include "../../GoldenTrace/GoldenTraceReferenceScene.h"
#include "../../GoldenTrace/GoldenTraceScenario.h"
#include "../../GoldenTrace/GoldenTraceScene.h"

namespace goldenTraceProjectileScenario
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
using goldenTraceReferenceScene::backOf;
using goldenTraceReferenceScene::downBackOf;
using goldenTraceReferenceScene::downOf;

inline constexpr uint32_t kSceneTicks = 340u;
inline constexpr uint32_t kMotionStartTick = 30u;
inline constexpr uint32_t kMotionPressTick = 35u;
inline constexpr uint32_t kHeldStartTick = 100u;
inline constexpr uint32_t kHeldEndTick = 148u;
inline constexpr uint32_t kPairedHeldStartTick = 200u;
inline constexpr uint32_t kPairedHeldEndTick = 248u;
inline constexpr uint32_t kThirdShotTick = 246u;
inline constexpr uint32_t kCancelTick = 320u;
inline constexpr uint32_t kFirstGuardStartTick = 30u;
inline constexpr uint32_t kFirstGuardEndTick = 70u;
inline constexpr uint32_t kSecondGuardStartTick = 140u;
inline constexpr uint32_t kSecondGuardEndTick = 170u;

inline constexpr ScriptRow kScript[] = {
    { kCharacterA, 1u, kMotionStartTick - 1u, kTowardB, kStill },
    { kCharacterA, kMotionStartTick, kMotionStartTick + 1u, kTowardB, backOf(kTowardB) },
    { kCharacterA, kMotionStartTick + 2u, kMotionStartTick + 3u, kTowardB, downBackOf(kTowardB) },
    { kCharacterA, kMotionStartTick + 4u, kMotionPressTick - 1u, kTowardB, downOf(kTowardB) },
    { kCharacterA, kMotionPressTick, kMotionPressTick, kTowardB, downOf(kTowardB), true, false, false },
    { kCharacterA, kMotionPressTick + 1u, kHeldStartTick - 1u, kTowardB, kStill },
    { kCharacterA, kHeldStartTick, kHeldEndTick, kTowardB, backOf(kTowardB), false, true, false },
    { kCharacterA, kHeldEndTick + 1u, kPairedHeldStartTick - 1u, kTowardB, kStill },
    { kCharacterA, kPairedHeldStartTick, kPairedHeldEndTick, kTowardA, backOf(kTowardA), false, true, false },
    { kCharacterA, kPairedHeldEndTick + 1u, kCancelTick - 1u, kTowardB, kStill },
    { kCharacterA, kCancelTick, kCancelTick, kTowardB, backOf(kTowardB), false, true, false },
    { kCharacterA, kCancelTick + 1u, kSceneTicks, kTowardB, kStill },
    { kCharacterB, 1u, kFirstGuardStartTick - 1u, kTowardA, kStill },
    { kCharacterB, kFirstGuardStartTick, kFirstGuardEndTick, kTowardA, kStill, false, false, true },
    { kCharacterB, kFirstGuardEndTick + 1u, kSecondGuardStartTick - 1u, kTowardB, kStill },
    { kCharacterB, kSecondGuardStartTick, kSecondGuardEndTick, kTowardA, kStill, false, false, true },
    { kCharacterB, kSecondGuardEndTick + 1u, kThirdShotTick - 1u, kTowardA, kStill },
    { kCharacterB, kThirdShotTick, kThirdShotTick, kTowardB, backOf(kTowardB), false, true, false },
    { kCharacterB, kThirdShotTick + 1u, kCancelTick - 1u, kTowardA, kStill },
    { kCharacterB, kCancelTick, kCancelTick, kTowardA, backOf(kTowardA), false, true, false },
    { kCharacterB, kCancelTick + 1u, kSceneTicks, kTowardA, kStill },
};

inline constexpr goldenTraceScene::Character kCharacters[] = { { kCharacterA, kSlotA, "A.", kSpawnA },
    { kCharacterB, kSlotB, "B.", kSpawnB } };
inline constexpr goldenTraceScene::SpawnPoint kSpawnTable[] = { { kSlotA, kSpawnA }, { kSlotB, kRespawnB } };

struct Scenario
{
    static constexpr const char* kGenerator = "BrawlerJoltProjectileGoldenTrace.Record";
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

static_assert(goldenTraceScene::Scenario<Scenario>, "the projectile scene provides everything goldenTraceScene::Scene reads");

} // namespace goldenTraceProjectileScenario
