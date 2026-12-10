// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/DAttackMachineSimulationRuntimeTweakables.h"
#include "OGBrawler/InputMapping/StickRouting.h"
#include "OGBrawler/DAttackCamera.h"
#include "OGBrawler/InputSequence/GameMotions.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGSimulation/SimulationFrame.h"
#include "glm/trigonometric.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <optional>
#include <utility>
#include <vector>

namespace stickRoutingTest
{
namespace
{
using dAttackMachineSimulation::MovementScheme;
using dInput::stickRouting::LogicalSticks;
using dInput::stickRouting::StickSources;
using dInput::stickRouting::routeSticks;

constexpr float kMoveDeadzone = 0.15f;
constexpr float kBackStopMaxMagnitude = dAttackMachineSimulation::kDefaultBackStopMaxMagnitude;

bool bitIdentical(const glm::vec2& a, const glm::vec2& b)
{
	return std::memcmp(&a, &b, sizeof(glm::vec2)) == 0;
}

glm::vec2 backStick(float magnitude, float degreesOffBack)
{
	const float radians = glm::radians(degreesOffBack);
	return glm::vec2(magnitude * std::sin(radians), magnitude * std::cos(radians));
}

const glm::vec2 kAimLeft(0.3f, 0.4f);

LogicalSticks routeRight(const glm::vec2& right, MovementScheme scheme, bool legacySwap, bool feedsAim,
	float backStopMaxMagnitude = kBackStopMaxMagnitude)
{
	return routeSticks(StickSources{ glm::vec2(0.f, 0.f), kAimLeft, right }, scheme, legacySwap, feedsAim, kMoveDeadzone,
		backStopMaxMagnitude);
}

TEST_CASE("StickRouting: scheme 3 with the right stick moving stops a light pull within the back-shortcut window",
	"[SimulatableBrawler][StickRouting][BackStop]")
{
	REQUIRE(glm::radians(20.f) < kBackShortcutStep.angleTolerance);
	REQUIRE(glm::radians(25.f) > kBackShortcutStep.angleTolerance);
	for (const bool legacySwap : { false, true })
	{
		for (const bool feedsAim : { false, true })
		{
			for (const auto& [magnitude, degrees] :
				{ std::pair{ 0.3f, 0.f }, std::pair{ 0.3f, 20.f }, std::pair{ 0.3f, -20.f }, std::pair{ 0.4f, 0.f } })
			{
				CAPTURE(legacySwap, feedsAim, magnitude, degrees);
				const LogicalSticks out =
					routeRight(backStick(magnitude, degrees), MovementScheme::AimRelativeSwapped, legacySwap, feedsAim);
				CHECK(bitIdentical(out.move, glm::vec2(0.f, 0.f)));
				CHECK(bitIdentical(out.aim, kAimLeft));
			}
		}
	}
}

} // namespace
} // namespace stickRoutingTest

#endif // WITH_LOW_LEVEL_TESTS
