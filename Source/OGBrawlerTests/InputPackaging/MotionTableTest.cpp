// SPDX-License-Identifier: BUSL-1.1
// docs/MotionTableTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/InputSequence/GameMotions.h"
#include "OGBrawler/InputSequence/InputSequence.h"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
namespace motionTableTest
{

struct Step
{
    std::uint32_t angleBits;
    std::uint32_t toleranceBits;
    std::uint8_t maxGapFrames;
};

struct Motion
{
    std::vector<Step> steps;
    std::uint8_t requiredButtonEdge;
    std::uint8_t windowAfterFinalStep;
    std::uint32_t actionId;
};

const std::vector<Motion> kTodaysTable = {
    { { { 0x40490fdbu, 0x3ec90fdbu, 8 }, { 0x4016cbe4u, 0x3ec90fdbu, 8 }, { 0x3fc90fdbu, 0x3ec90fdbu, 8 } }, 0b01, 6, 1u },
    { { { 0x40490fdbu, 0x3ec90fdbu, 8 }, { 0xc016cbe4u, 0x3ec90fdbu, 8 }, { 0xbfc90fdbu, 0x3ec90fdbu, 8 } }, 0b01, 6, 1u },
    { { { 0x40490fdbu, 0x3ec90fdbu, 8 } }, 0b10, 6, 1u },
};

std::string describeStep(std::uint32_t angleBits, std::uint32_t toleranceBits, unsigned maxGapFrames)
{
    char buffer[96];
    std::snprintf(buffer, sizeof(buffer), "{angle 0x%08x tol 0x%08x gap %u}", static_cast<unsigned>(angleBits),
        static_cast<unsigned>(toleranceBits), maxGapFrames);
    return buffer;
}

std::string describeTail(unsigned edge, unsigned window, std::uint32_t actionId, std::size_t stepCount)
{
    char buffer[96];
    std::snprintf(buffer, sizeof(buffer), " steps %zu edge 0x%x window %u action %u", stepCount, edge, window,
        static_cast<unsigned>(actionId));
    return buffer;
}

std::string describe(const inputSequence::MotionCommand& motion)
{
    std::string text;
    for (const inputSequence::MotionStep& step : motion.steps)
        text += describeStep(std::bit_cast<std::uint32_t>(step.targetAngle),
            std::bit_cast<std::uint32_t>(step.angleTolerance), step.maxGapFrames);
    return text + describeTail(motion.requiredButtonEdge, motion.windowAfterFinalStep, motion.actionId,
        motion.steps.size());
}

std::string describe(const Motion& motion)
{
    std::string text;
    for (const Step& step : motion.steps)
        text += describeStep(step.angleBits, step.toleranceBits, step.maxGapFrames);
    return text + describeTail(motion.requiredButtonEdge, motion.windowAfterFinalStep, motion.actionId,
        motion.steps.size());
}

} // namespace motionTableTest
} // namespace

TEST_CASE("InputSequence.MotionTable.GameMotionsIsTodaysTableElementForElement", "[InputSequence][MotionTable]")
{
    using namespace motionTableTest;

    REQUIRE(brawlerAttack::gameMotions().size() == kTodaysTable.size());
    for (std::size_t index = 0; index < kTodaysTable.size(); ++index)
    {
        INFO("motion " << index);
        CHECK(describe(brawlerAttack::gameMotions()[index]) == describe(kTodaysTable[index]));
    }
}

#endif
