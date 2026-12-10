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

    const glm::vec3 kThirtyDegreeNormal(0.f, std::cos(glm::radians(30.f)), std::sin(glm::radians(30.f)));

    brawlerGround::GroundSample slopeSample()
    {
        brawlerGround::GroundSample sample;
        sample.normal = kThirtyDegreeNormal;
        return sample;
    }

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

    glm::vec3 projectOntoPlane(const glm::vec3& v, const glm::vec3& n)
    {
        return glm::normalize(v - glm::dot(v, n) * n);
    }

    float angleBetween(const glm::vec3& a, const glm::vec3& b)
    {
        return std::atan2(glm::length(glm::cross(a, b)), glm::dot(a, b));
    }
} // namespace
} // namespace groundAlignedMachineTests

TEST_CASE("GroundAlignedMachine.HadoukenLaunchesAlongTheGroundPlane", "[DAttack]")
{
    using namespace groundAlignedMachineTests;
    const glm::vec3 n = kThirtyDegreeNormal;
    const glm::vec3 capsule(0.25f, 1.f, -0.5f);
    const simulatableBrawler::StaticData staticData;
    const float spawnHeightOffset = staticData.m_projectileStaticData.spawnHeightOffset;

    float worstOffPlane = 0.f;
    float worstLength = 0.f;
    float worstClearance = 0.f;
    float worstHeading = 0.f;
    int pending = 0;
    const std::vector<glm::vec3> aims = sweepAims();
    for (const glm::vec3& aim : aims)
    {
        const MachineTickResult r = hadoukenLaunch(aim, capsule, slopeSample());
        pending += r.projectileIC.spawnRequestPending == 1u ? 1 : 0;
        const glm::vec3 dir = r.projectileIC.spawnDir;
        worstOffPlane = std::max(worstOffPlane, std::abs(glm::dot(dir, n)));
        worstLength = std::max(worstLength, std::abs(glm::length(dir) - 1.f));
        worstClearance = std::max(worstClearance, std::abs(glm::dot(r.projectileIC.spawnPos - capsule, n) - spawnHeightOffset));
        const float heading = angleBetween(dir, projectOntoPlane(aim, n));
        worstHeading = heading <= worstHeading ? worstHeading : heading;
    }

    INFO("worst |spawnDir . n| = " << worstOffPlane << ", worst ||spawnDir| - 1| = " << worstLength
        << ", worst |(spawnPos - capsule) . n - h| = " << worstClearance << ", worst heading error = " << worstHeading);
    CHECK(pending == 360);
    CHECK(worstOffPlane <= 1.e-6f);
    CHECK(worstLength <= 1.e-6f);
    CHECK(worstClearance <= 1.e-6f);
    CHECK(worstHeading <= 1.e-5f);
}

#endif
