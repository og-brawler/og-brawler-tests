#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/GoldenTraceSlopeScenario-rationale.md

#include <array>
#include <cstddef>
#include <cstdint>

#include "glm/gtc/quaternion.hpp"
#include "glm/vec3.hpp"

#include "GoldenTraceScenario.h"
#include "GoldenTraceScene.h"

#include "OGSimulation/StaticGeometry.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"

namespace goldenTraceSlopeScenario
{

using goldenTraceScenario::InputRow;
using goldenTraceScenario::kDtSeconds;

inline constexpr unsigned int kCharacterA = 1u;
inline constexpr unsigned int kCharacterB = 2u;
inline constexpr unsigned int kCharacterC = 3u;
inline constexpr unsigned int kCharacterD = 4u;
inline constexpr unsigned int kCharacterE = 5u;
inline constexpr unsigned int kCharacterF = 6u;
inline constexpr unsigned int kCharacterG = 7u;

inline constexpr float kSlopeAngleDeg = 30.f;
inline constexpr float kHalfAngleCos = 0.9659258f;
inline constexpr float kHalfAngleSin = 0.25881904f;
inline constexpr glm::vec3 kFaceNormal{ 0.f, 0.8660254f, 0.5f };
inline constexpr glm::vec3 kUpTheFallLine{ 0.f, 0.5f, -0.8660254f };
inline constexpr glm::vec3 kFacePoint{ 0.f, 8.f, 0.f };
inline constexpr glm::vec3 kSlopeCentre{ 0.f, 7.7834935f, -0.125f };
inline constexpr glm::vec3 kSlopeHalfExtents{ 6.f, 0.25f, 12.f };

inline constexpr float kLowerCreaseZ = 10.392304f;
inline constexpr float kLowerCreaseHeight = 2.f;
inline constexpr float kUpperCreaseZ = -10.392304f;
inline constexpr float kUpperCreaseHeight = 14.f;
inline constexpr float kHalfWidth = 6.f;

inline constexpr glm::vec3 kLandingCentre{ 0.f, 1.75f, 15.892304f };
inline constexpr glm::vec3 kLandingHalfExtents{ 6.f, 0.25f, 6.5f };
inline constexpr glm::vec3 kPlateauCentre{ 0.f, 13.75f, -14.392304f };
inline constexpr glm::vec3 kPlateauHalfExtents{ 6.f, 0.25f, 4.f };

inline constexpr glm::vec3 kFaceA{ 0.f, 8.f, 0.f };
inline constexpr glm::vec3 kFaceB{ 0.f, 9.f, -1.7320508f };
inline constexpr glm::vec3 kFaceC{ 0.f, 7.f, 1.7320508f };
inline constexpr glm::vec3 kFaceD{ -2.f, 8.f, 0.f };
inline constexpr glm::vec3 kFaceE{ 2.f, 8.f, 0.f };
inline constexpr glm::vec3 kFaceBelowC{ 0.f, 6.f, 3.4641016f };
inline constexpr glm::vec3 kLowerF{ -1.f, 2.15f, 10.132497f };
inline constexpr glm::vec3 kLowerG{ 1.f, 2.f, 10.692305f };
inline constexpr glm::vec3 kUpperF{ -1.f, 13.95f, -10.305702f };
inline constexpr glm::vec3 kUpperG{ 1.f, 14.f, -10.692305f };
inline constexpr glm::vec3 kCreaseWalkStart{ -4.5f, 2.5f, 9.526279f };

inline constexpr float kSpawnHeight = 1.5f;
inline constexpr float kTeleportHeight = 1.2f;

constexpr glm::vec3 raised(const glm::vec3& facePoint, float height)
{
    return glm::vec3(facePoint.x, facePoint.y + height, facePoint.z);
}

inline constexpr glm::vec3 kTowardPlusX{ 1.f, 0.f, 0.f };
inline constexpr glm::vec3 kStill{ 0.f, 0.f, 0.f };
inline constexpr glm::vec3 kLowerFToG{ 0.9629881f, 0.f, 0.26954404f };
inline constexpr glm::vec3 kLowerGToF{ -0.9629881f, 0.f, -0.26954404f };
inline constexpr glm::vec3 kUpperFToG{ 0.9818251f, 0.f, -0.18978804f };
inline constexpr glm::vec3 kUpperGToF{ -0.9818251f, 0.f, 0.18978804f };

inline constexpr uint32_t kIdleTicks = 60u;
inline constexpr uint32_t kSettleTicks = 35u;
inline constexpr uint32_t kSlideSlotTicks = 110u;
inline constexpr uint32_t kLaunchSlotTicks = 180u;
inline constexpr uint32_t kShotSlotTicks = 95u;
inline constexpr uint32_t kCreaseWalkSlotTicks = 165u;
inline constexpr uint32_t kSlotTicks[] = { kLaunchSlotTicks, kSlideSlotTicks, kSlideSlotTicks, kLaunchSlotTicks, kLaunchSlotTicks,
    kSlideSlotTicks, kSlideSlotTicks, kLaunchSlotTicks, kShotSlotTicks, kCreaseWalkSlotTicks };
inline constexpr std::size_t kSlotCount = std::size(kSlotTicks);

constexpr uint32_t slotStart(std::size_t slot)
{
    uint32_t start = kIdleTicks + 1u;
    for (std::size_t index = 0; index + 1u < slot; ++index)
        start += kSlotTicks[index];
    return start;
}

constexpr uint32_t actionTick(std::size_t slot) { return slotStart(slot) + kSettleTicks; }

inline constexpr uint32_t kScenarioTicks = slotStart(kSlotCount + 1u) - 1u;
static_assert(kScenarioTicks <= 1500u, "the slope scenario stays within its 1500-tick budget");

constexpr bool isSampleTick(uint32_t tick)
{
    return tick <= goldenTraceScenario::kDenseThroughTick || tick % goldenTraceScenario::kSparseEveryTicks == 0u;
}

inline constexpr uint32_t kCreaseWalkTeleportTick = slotStart(10u);
inline constexpr uint32_t kCreaseWalkFirstTick = kCreaseWalkTeleportTick + 25u;
inline constexpr uint32_t kCreaseWalkLastTick = kCreaseWalkFirstTick + 59u;
inline constexpr uint32_t kCreaseSwingTick = kCreaseWalkLastTick + 26u;

inline simulatableBrawler::StaticData slopeStaticData(float gravityScale)
{
    return goldenTraceScenario::scenarioStaticData(gravityScale);
}

inline StaticWorldDescription slopeStatics()
{
    const glm::quat identity = glm::quat(1.f, 0.f, 0.f, 0.f);
    StaticWorldDescription description;
    description.shapes.push_back(goldenTraceScenario::staticBox(kSlopeCentre, glm::quat(kHalfAngleCos, kHalfAngleSin, -0.f, 0.f),
        kSlopeHalfExtents, 1u));
    description.shapes.push_back(goldenTraceScenario::staticBox(kLandingCentre, identity, kLandingHalfExtents, 2u));
    description.shapes.push_back(goldenTraceScenario::staticBox(kPlateauCentre, identity, kPlateauHalfExtents, 3u));
    return description;
}

enum class Swing
{
    Right,
    Left,
    Overhead,
};

constexpr InputRow still(unsigned int id, uint32_t firstTick, uint32_t lastTick, const glm::vec3& aim)
{
    return InputRow{ id, firstTick, lastTick, aim, kStill };
}

constexpr InputRow walk(unsigned int id, uint32_t firstTick, uint32_t lastTick, const glm::vec3& direction)
{
    return InputRow{ id, firstTick, lastTick, direction, direction, 0.f, 1.f };
}

constexpr InputRow swing(unsigned int id, uint32_t tick, const glm::vec3& aim, Swing side)
{
    if (side == Swing::Overhead)
        return InputRow{ id, tick, tick, aim, kStill, 0.f, 0.f, true };
    if (side == Swing::Right)
        return InputRow{ id, tick, tick, aim, glm::vec3(aim.z, 0.f, -aim.x), 1.f, 0.f, true };
    return InputRow{ id, tick, tick, aim, glm::vec3(-aim.z, 0.f, aim.x), -1.f, 0.f, true };
}

inline constexpr goldenTraceScene::Character kCharacters[] = {
    { kCharacterA, 0u, "A.", raised(kFaceA, kSpawnHeight) },
    { kCharacterB, 1u, "B.", raised(kFaceB, kSpawnHeight) },
    { kCharacterC, 2u, "C.", raised(kFaceC, kSpawnHeight) },
    { kCharacterD, 3u, "D.", raised(kFaceD, kSpawnHeight) },
    { kCharacterE, 4u, "E.", raised(kFaceE, kSpawnHeight) },
    { kCharacterF, 5u, "F.", raised(kLowerF, kSpawnHeight) },
    { kCharacterG, 6u, "G.", raised(kLowerG, kSpawnHeight) },
};

inline constexpr goldenTraceScene::SpawnPoint kSpawnTable[] = {
    { 0u, raised(kFaceA, kSpawnHeight) },
    { 1u, raised(kFaceB, kSpawnHeight) },
    { 2u, raised(kFaceC, kSpawnHeight) },
    { 3u, raised(kFaceD, kSpawnHeight) },
    { 4u, raised(kFaceE, kSpawnHeight) },
    { 5u, raised(kLowerF, kSpawnHeight) },
    { 6u, raised(kLowerG, kSpawnHeight) },
};

inline constexpr goldenTraceScene::Teleport kTeleports[] = {
    { kCharacterB, slotStart(2u), raised(kFaceB, kTeleportHeight) },
    { kCharacterC, slotStart(3u), raised(kFaceC, kTeleportHeight) },
    { kCharacterD, slotStart(10u), raised(kFaceBelowC, kTeleportHeight) },
    { kCharacterF, slotStart(2u), raised(kLowerF, kTeleportHeight) },
    { kCharacterG, slotStart(2u), raised(kLowerG, kTeleportHeight) },
    { kCharacterF, slotStart(3u), raised(kLowerF, kTeleportHeight) },
    { kCharacterG, slotStart(3u), raised(kLowerG, kTeleportHeight) },
    { kCharacterF, slotStart(4u), raised(kLowerF, kTeleportHeight) },
    { kCharacterG, slotStart(4u), raised(kLowerG, kTeleportHeight) },
    { kCharacterF, slotStart(5u), raised(kUpperF, kTeleportHeight) },
    { kCharacterG, slotStart(5u), raised(kUpperG, kTeleportHeight) },
    { kCharacterF, slotStart(6u), raised(kUpperF, kTeleportHeight) },
    { kCharacterG, slotStart(6u), raised(kUpperG, kTeleportHeight) },
    { kCharacterF, slotStart(7u), raised(kUpperF, kTeleportHeight) },
    { kCharacterG, slotStart(7u), raised(kUpperG, kTeleportHeight) },
    { kCharacterF, slotStart(8u), raised(kUpperF, kTeleportHeight) },
    { kCharacterG, slotStart(8u), raised(kUpperG, kTeleportHeight) },
    { kCharacterA, kCreaseWalkTeleportTick, raised(kCreaseWalkStart, kTeleportHeight) },
};

static_assert(std::size(kCharacters) <= kMaxSimulatableSlots, "the slope scenario's characters fit the world's body slots");

} // namespace goldenTraceSlopeScenario
