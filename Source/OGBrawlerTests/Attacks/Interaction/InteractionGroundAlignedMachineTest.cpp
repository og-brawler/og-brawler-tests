// SPDX-License-Identifier: BUSL-1.1
#if WITH_LOW_LEVEL_TESTS

#include <algorithm>
#include <cmath>
#include <vector>

#include "catch_amalgamated.hpp"

#include "glm/geometric.hpp"
#include "glm/gtc/matrix_transform.hpp"
#include "glm/mat3x3.hpp"
#include "glm/mat4x4.hpp"
#include "glm/vec3.hpp"

#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SurfaceFrame.h"
#include "OGSimulation/SimTrig.h"

#include "../../GroundAlignedMachineRig.h"

namespace groundAlignedMachineTests
{
namespace
{
    using namespace groundAlignedMachineRig;

    std::vector<glm::vec3> sweepAims()
    {
        std::vector<glm::vec3> aims;
        for (int degree = 0; degree < 360; ++degree)
        {
            const float heading = glm::radians(static_cast<float>(degree));
            const float height = -0.35f + 0.25f * std::sin(3.f * heading);
            aims.push_back(glm::normalize(std::cos(heading) * simFrame::kForward + std::sin(heading) * simFrame::kLeft
                + height * simFrame::kUp));
        }
        return aims;
    }

    float maxAbsDifference(const glm::vec3& a, const glm::vec3& b)
    {
        return std::max({std::abs(a.x - b.x), std::abs(a.y - b.y), std::abs(a.z - b.z)});
    }

    float maxAbsDifference(const glm::mat3& a, const glm::mat3& b)
    {
        float worst = 0.f;
        for (glm::length_t column = 0; column < 3; ++column)
        {
            worst = std::max(worst, maxAbsDifference(a[column], b[column]));
        }
        return worst;
    }

    glm::vec3 localHeading(float angleAboutUp)
    {
        return std::cos(angleAboutUp) * simFrame::kForward - std::sin(angleAboutUp) * simFrame::kRight;
    }

    struct TodaysSwingIC
    {
        float angle;
        glm::vec3 axis;
    };

    TodaysSwingIC todaysSwingIC(const glm::vec3& aim)
    {
        const glm::vec3 aimDirection = glm::normalize(simFrame::flatten(aim));
        constexpr glm::vec3 defaultForward = simFrame::kForward;
        constexpr glm::vec3 aimFallbackAxis = simFrame::withHeight(glm::vec3(0.f), -1.f);
        const float aimDot = glm::dot(aimDirection, defaultForward);
        const float aimAngle = simTrig::acos(aimDot);
        const bool aimEqualsForward = glm::abs(glm::abs(aimDot) - 1.f) < 0.0001f;
        const glm::vec3 aimRotationAxis =
            aimEqualsForward ? aimFallbackAxis : glm::normalize(glm::cross(defaultForward, aimDirection));
        return TodaysSwingIC{aimAngle, aimRotationAxis};
    }

    TodaysSwingIC generalSwingIC(const TodaysSwingIC& turn, const glm::vec3& normal)
    {
        const surfaceFrame::AngleAxis frame = surfaceFrame::toAngleAxis(surfaceFrame::tiltMatrix(normal)
            * glm::mat3(simTrig::rotate(glm::mat4(1.f), turn.angle, turn.axis)));
        return TodaysSwingIC{frame.angle, frame.axis};
    }

    glm::mat3 rotationOf(float angle, const glm::vec3& axis)
    {
        return glm::mat3(simTrig::rotate(glm::mat4(1.f), angle, axis));
    }

    struct TodaysLaunch
    {
        glm::vec3 spawnPos;
        glm::vec3 spawnDir;
    };

    TodaysLaunch todaysLaunch(const glm::vec3& aim, const glm::vec3& capsulePosition)
    {
        const simulatableBrawler::StaticData staticData;
        const brawlerProjectileSimulation::StaticData& projSD = staticData.m_projectileStaticData;
        const glm::vec3 parentPosition = glm::vec3(glm::translate(glm::mat4(1.f), capsulePosition)[3]);
        constexpr glm::vec3 aimFallback = simFrame::kForward;
        const glm::vec3 aimXYraw = simFrame::flatten(aim);
        const glm::vec3 aimXY = (glm::length(aimXYraw) < 0.0001f) ? aimFallback : glm::normalize(aimXYraw);
        return TodaysLaunch{
            parentPosition + aimXY * projSD.spawnForwardOffset + simFrame::withHeight(glm::vec3(0.f), projSD.spawnHeightOffset),
            aimXY};
    }

    std::vector<glm::vec3> flatAims()
    {
        std::vector<glm::vec3> aims = sweepAims();
        aims.push_back(simFrame::kForward);
        aims.push_back(-simFrame::kForward);
        aims.push_back(glm::normalize(localHeading(0.005f) - 0.4f * simFrame::kUp));
        aims.push_back(glm::normalize(localHeading(glm::pi<float>() - 0.005f) - 0.4f * simFrame::kUp));
        aims.push_back(simFrame::kRight);
        aims.push_back(simFrame::kLeft);
        return aims;
    }
} // namespace
} // namespace groundAlignedMachineTests

TEST_CASE("GroundAlignedMachine.FlatSampleReproducesTodaysInitialConditions", "[DAttack]")
{
    using namespace groundAlignedMachineTests;
    const glm::vec3 capsule(0.25f, 1.f, -0.5f);

    const brawlerGround::GroundSample flat{};
    int swingMismatches = 0;
    int launchMismatches = 0;
    float worstRotation = 0.f;
    const std::vector<glm::vec3> aims = flatAims();
    for (const glm::vec3& aim : aims)
    {
        const MachineTickResult swing = swingStart(aim, flat);
        const TodaysSwingIC today = todaysSwingIC(aim);
        const TodaysSwingIC general = generalSwingIC(today, flat.normal);
        if (!(simFrameDetail::sameBits(swing.radialIC.initialAimAngle, general.angle)
                && simFrameDetail::sameBits(swing.radialIC.initialAimRotationAxis, general.axis)))
        {
            ++swingMismatches;
            UNSCOPED_INFO("swing aim (" << aim.x << ", " << aim.y << ", " << aim.z << "): angle " << swing.radialIC.initialAimAngle
                << " vs " << general.angle << ", axis (" << swing.radialIC.initialAimRotationAxis.x << ", "
                << swing.radialIC.initialAimRotationAxis.y << ", " << swing.radialIC.initialAimRotationAxis.z << ") vs ("
                << general.axis.x << ", " << general.axis.y << ", " << general.axis.z << ")");
        }
        worstRotation = std::max(worstRotation,
            maxAbsDifference(rotationOf(swing.radialIC.initialAimAngle, swing.radialIC.initialAimRotationAxis),
                rotationOf(today.angle, today.axis)));

        const MachineTickResult launch = hadoukenLaunch(aim, capsule, brawlerGround::GroundSample{});
        const TodaysLaunch todayLaunch = todaysLaunch(aim, capsule);
        if (!(simFrameDetail::sameBits(launch.projectileIC.spawnPos, todayLaunch.spawnPos)
                && simFrameDetail::sameBits(launch.projectileIC.spawnDir, todayLaunch.spawnDir)))
        {
            ++launchMismatches;
            UNSCOPED_INFO("launch aim (" << aim.x << ", " << aim.y << ", " << aim.z << ") differs");
        }
    }

    INFO(aims.size() << " aims, worst rotation difference " << worstRotation);
    CHECK(swingMismatches == 0);
    CHECK(launchMismatches == 0);
    CHECK(worstRotation <= 5.e-7f);

    for (const glm::vec3& pole : {simFrame::kForward, -simFrame::kForward})
    {
        INFO("pole aim (" << pole.x << ", " << pole.y << ", " << pole.z << ")");
        const MachineTickResult swing = swingStart(pole, flat);
        const TodaysSwingIC today = todaysSwingIC(pole);
        CHECK(today.axis == glm::vec3(0.f, -1.f, 0.f));
        CHECK(swing.radialIC.initialAimRotationAxis == glm::vec3(0.f, 1.f, 0.f));
        CHECK(maxAbsDifference(rotationOf(swing.radialIC.initialAimAngle, swing.radialIC.initialAimRotationAxis),
                  rotationOf(today.angle, today.axis))
            <= 2.e-7f);
    }
}

#endif
