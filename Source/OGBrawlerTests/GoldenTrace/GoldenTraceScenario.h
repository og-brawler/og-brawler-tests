#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/GoldenTraceScenario-rationale.md

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "glm/gtc/matrix_transform.hpp"
#include "glm/gtc/quaternion.hpp"
#include "glm/mat4x4.hpp"
#include "glm/vec3.hpp"

#include "OGSimulation/QueryGeometry.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/StaticGeometry.h"
#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"

namespace goldenTraceScenario
{

using Frame = simFrame;

inline constexpr uint32_t kScenarioTicks = 600u;
inline constexpr uint32_t kDenseThroughTick = 300u;
inline constexpr uint32_t kSparseEveryTicks = 5u;
inline constexpr float kDtSeconds = 0.016667f;

inline constexpr unsigned int kCharacterA = 1u;
inline constexpr unsigned int kCharacterB = 2u;
inline constexpr uint32_t kSlotA = 0u;
inline constexpr uint32_t kSlotB = 1u;

constexpr bool isSampleTick(uint32_t tick)
{
    return tick <= kDenseThroughTick || tick % kSparseEveryTicks == 0u;
}

inline constexpr glm::vec3 kSpawnA{ 0.f, 1.5f, -20.f };
inline constexpr glm::vec3 kSpawnB{ 1.8f, 1.5f, -20.f };
inline constexpr glm::vec3 kRespawnB{ 1.85f, 1.5f, -22.415f };

inline constexpr float kFloorStart = 19.f;
inline constexpr glm::vec3 kFloorCentre{ 0.75f, -0.25f, -22.f };
inline constexpr glm::vec3 kFloorHalfExtents{ 2.25f, 0.25f, 3.f };

inline constexpr float kRampFoot = 20.5f;
inline constexpr float kRampTop = 21.324244f;
inline constexpr float kRampAngleDeg = 20.f;
inline constexpr glm::vec3 kRampCentre{ 0.f, 0.05603074f, -20.946323f };
inline constexpr glm::vec3 kRampHalfExtents{ 0.6f, 0.1f, 0.43857065f };

inline constexpr float kStepHeight = 0.3f;
inline constexpr float kStepEdge = 21.8f;
inline constexpr glm::vec3 kPlateauCentre{ 0.f, 0.15f, -21.562122f };
inline constexpr glm::vec3 kPlateauHalfExtents{ 0.6f, 0.15f, 0.23787838f };

inline constexpr float kStaticFriction = 0.7f;
inline constexpr float kStaticRestitution = 0.3f;

inline constexpr brawlerMovementSimulation::MovementModel kMovementModel = brawlerMovementSimulation::MovementModel::ContinuousAccelBrake;
inline constexpr float kMaxWalkSpeed = 1.f;
inline constexpr uint32_t kStepPeriodTicks = 20u;
inline constexpr float kStepSpeed = 1.f;
inline constexpr float kGravity = -9.8f;

inline simulatableBrawler::StaticData scenarioStaticData(float gravityScale)
{
    return simulatableBrawler::StaticData(kMovementModel, kMaxWalkSpeed, kStepPeriodTicks, kStepSpeed, kGravity * gravityScale);
}

inline StaticShapeDescriptor staticBox(const glm::vec3& centre, const glm::quat& rotation, const glm::vec3& halfExtents, uint64_t stableKey)
{
    StaticShapeDescriptor descriptor;
    descriptor.shape = StaticBox{ halfExtents };
    descriptor.localToWorld = glm::translate(glm::mat4(1.f), centre) * glm::mat4_cast(rotation);
    descriptor.categories = CollisionCategories::single(collisionCategory::world);
    descriptor.blockingCategories = collisionCategory::bodyGuardProjectile | collisionCategory::worldAndCharacter
        | CollisionCategories::single(collisionCategory::queryRouting);
    descriptor.friction = kStaticFriction;
    descriptor.restitution = kStaticRestitution;
    descriptor.stableKey = stableKey;
    return descriptor;
}

inline StaticWorldDescription arenaStatics()
{
    const glm::quat identity = glm::quat(1.f, -0.f, -0.f, 0.f);
    StaticWorldDescription description;

    description.shapes.push_back(staticBox(kFloorCentre, identity, kFloorHalfExtents, 1u));

    const double angle = double(kRampAngleDeg) * 3.14159265358979323846 / 180.0;
    description.shapes.push_back(staticBox(kRampCentre,
        glm::quat(float(std::cos(0.5 * angle)), float(std::sin(0.5 * angle)), -0.f, 0.f), kRampHalfExtents, 2u));

    description.shapes.push_back(staticBox(kPlateauCentre, identity, kPlateauHalfExtents, 3u));

    return description;
}

struct InputRow
{
    unsigned int characterId = 0u;
    uint32_t firstTick = 0u;
    uint32_t lastTick = 0u;
    glm::vec3 aim = glm::vec3(0.f);
    glm::vec3 move = glm::vec3(0.f);
    float stickX = 0.f;
    float stickY = 0.f;
    bool attackLeft = false;
    bool attackRight = false;
    uint32_t actionId = 0u;
    bool holdGuard = false;
};

inline constexpr glm::vec3 kTowardB{ 1.f, 0.f, -0.f };
inline constexpr glm::vec3 kTowardA{ -1.f, 0.f, -0.f };
inline constexpr glm::vec3 kAlongTheArena{ 0.f, 0.f, -1.f };
inline constexpr glm::vec3 kBackAlongTheArena{ 0.f, 0.f, 1.f };
inline constexpr glm::vec3 kStill{ 0.f, 0.f, -0.f };
inline constexpr float kGuardOffsetSin = 0.5646425f;
inline constexpr float kGuardOffsetCos = 0.8253356f;
inline constexpr glm::vec3 kGuardBlocksRightSwing{ -kGuardOffsetCos, 0.f, -kGuardOffsetSin };
inline constexpr glm::vec3 kGuardBlocksLeftSwing{ -kGuardOffsetCos, 0.f, kGuardOffsetSin };

} // namespace goldenTraceScenario
