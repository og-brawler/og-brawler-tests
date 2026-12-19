#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/GoldenTraceInteractionScenario-rationale.md

#include <cstdint>
#include <span>

#include "glm/vec3.hpp"

#include "../../GoldenTrace/GoldenTraceReferenceScene.h"
#include "../../GoldenTrace/GoldenTraceScenario.h"
#include "../../GoldenTrace/GoldenTraceScene.h"

namespace goldenTraceInteractionScenario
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
using goldenTraceReferenceScene::backTurnedLeftOf;

inline constexpr uint32_t kSceneTicks = 330u;
inline constexpr uint32_t kOpeningSwingTick = 30u;
inline constexpr uint32_t kDeferringHoldStartTick = 52u;
inline constexpr uint32_t kDeferringHoldEndTick = 74u;
inline constexpr uint32_t kBlockedSwingTick = 120u;
inline constexpr uint32_t kBlockedShotTick = 160u;
inline constexpr uint32_t kGuardStartTick = 115u;
inline constexpr uint32_t kGuardEndTick = 175u;
inline constexpr uint32_t kSetUpTick = 195u;
inline constexpr uint32_t kInterruptingSwingTick = 207u;
inline constexpr uint32_t kLongShotTick = 230u;
inline constexpr uint32_t kSlideStopTick = 232u;
inline constexpr uint32_t kMeetingSwingTick = 263u;
inline constexpr uint32_t kMeetingTick = 276u;
inline constexpr uint32_t kReturnTick = 284u;
inline constexpr uint32_t kOnFlinchShotTick = 297u;
inline constexpr float kStandingHeight = 1.06f;
inline constexpr float kLaneX = 2.f;
inline constexpr glm::vec3 kShooterMark{ kLaneX, kStandingHeight, -20.6f };
inline constexpr glm::vec3 kInterrupterMark{ kLaneX, kStandingHeight, -19.6f };
inline constexpr glm::vec3 kMeetingShooterMark{ kLaneX, kStandingHeight, -27.75f };
inline constexpr glm::vec3 kMeetingTargetMark{ kLaneX, kStandingHeight, -28.75f };
inline constexpr glm::vec3 kReturnShooterMark{ kLaneX, kStandingHeight, -22.f };
inline constexpr glm::vec3 kReturnTargetMark{ kLaneX, kStandingHeight, -23.2f };

inline constexpr ScriptRow kScript[] = {
    { kCharacterA, 1u, kOpeningSwingTick - 1u, kTowardA, kStill },
    { kCharacterA, kOpeningSwingTick, kOpeningSwingTick, kTowardA, kBackAlongTheArena, true, false, false },
    { kCharacterA, kOpeningSwingTick + 1u, kDeferringHoldStartTick - 1u, kTowardA, kStill },
    { kCharacterA, kDeferringHoldStartTick, kDeferringHoldEndTick, kTowardA, backTurnedLeftOf(kTowardA), false, true, false },
    { kCharacterA, kDeferringHoldEndTick + 1u, kBlockedSwingTick - 1u, kTowardB, kStill },
    { kCharacterA, kBlockedSwingTick, kBlockedSwingTick, kTowardB, kStill, true, false, false },
    { kCharacterA, kBlockedSwingTick + 1u, kBlockedShotTick - 1u, kTowardB, kStill },
    { kCharacterA, kBlockedShotTick, kBlockedShotTick, kTowardB, backOf(kTowardB), false, true, false },
    { kCharacterA, kBlockedShotTick + 1u, kLongShotTick - 1u, kAlongTheArena, kStill },
    { kCharacterA, kLongShotTick, kLongShotTick, kAlongTheArena, backOf(kAlongTheArena), false, true, false },
    { kCharacterA, kLongShotTick + 1u, kMeetingSwingTick - 1u, kAlongTheArena, kStill },
    { kCharacterA, kMeetingSwingTick, kMeetingSwingTick, kAlongTheArena, kStill, true, false, false },
    { kCharacterA, kMeetingSwingTick + 1u, kOnFlinchShotTick - 1u, kAlongTheArena, kStill },
    { kCharacterA, kOnFlinchShotTick, kOnFlinchShotTick, kAlongTheArena, backOf(kAlongTheArena), false, true, false },
    { kCharacterA, kOnFlinchShotTick + 1u, kSceneTicks, kAlongTheArena, kStill },
    { kCharacterB, 1u, kGuardStartTick - 1u, kTowardA, kStill },
    { kCharacterB, kGuardStartTick, kGuardEndTick, kTowardA, kStill, false, false, true },
    { kCharacterB, kGuardEndTick + 1u, kInterruptingSwingTick - 1u, kAlongTheArena, kStill },
    { kCharacterB, kInterruptingSwingTick, kInterruptingSwingTick, kAlongTheArena, kTowardA, true, false, false },
    { kCharacterB, kInterruptingSwingTick + 1u, kSceneTicks, kAlongTheArena, kStill },
};

inline constexpr goldenTraceScene::Teleport kTeleports[] = {
    { kCharacterA, kSetUpTick, kShooterMark },
    { kCharacterB, kSetUpTick, kInterrupterMark },
    { kCharacterA, kSlideStopTick, kShooterMark },
    { kCharacterA, kMeetingTick, kMeetingShooterMark },
    { kCharacterB, kMeetingTick, kMeetingTargetMark },
    { kCharacterA, kReturnTick, kReturnShooterMark },
    { kCharacterB, kReturnTick, kReturnTargetMark },
};

inline constexpr goldenTraceScene::Character kCharacters[] = { { kCharacterA, kSlotA, "A.", kSpawnA },
    { kCharacterB, kSlotB, "B.", kSpawnB } };
inline constexpr goldenTraceScene::SpawnPoint kSpawnTable[] = { { kSlotA, kSpawnA }, { kSlotB, kRespawnB } };

struct Scenario
{
    static constexpr const char* kGenerator = "BrawlerJoltInteractionGoldenTrace.Record";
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
    static std::span<const goldenTraceScene::Teleport> teleports() { return kTeleports; }
};

static_assert(goldenTraceScene::Scenario<Scenario>, "the interaction scene provides everything goldenTraceScene::Scene reads");

} // namespace goldenTraceInteractionScenario
