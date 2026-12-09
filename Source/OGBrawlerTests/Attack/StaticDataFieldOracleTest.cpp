// SPDX-License-Identifier: BUSL-1.1
// docs/StaticDataFieldOracleTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/SimulatableBrawlerTypes.h"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <vector>

#include "glm/mat4x4.hpp"
#include "glm/vec3.hpp"

namespace
{
namespace staticDataFieldOracle
{

struct Field
{
    const char* path;
    char kind;
    std::uint64_t bits;
};

} // namespace staticDataFieldOracle
} // namespace

#if __has_include("StaticDataFieldOracle.inl")
#include "StaticDataFieldOracle.inl"
#define OG_STATIC_DATA_FIELD_ORACLE_RECORDED 1
#else
#define OG_STATIC_DATA_FIELD_ORACLE_RECORDED 0
#endif

namespace
{
namespace staticDataFieldOracle
{

static_assert(sizeof(DAttackCircle) == 24u, "DAttackCircle has a field the static data field oracle does not read: add its row");
static_assert(sizeof(DAttackRadialSequencePoint) == 12u,
    "DAttackRadialSequencePoint has a field the static data field oracle does not read: add its row");
static_assert(sizeof(HitReactionSpec) == 16u,
    "HitReactionSpec has a field the static data field oracle does not read: add its row to collectReaction");
static_assert(sizeof(brawlerRadial::MeleeHitReactionSpec) == 32u,
    "brawlerRadial::MeleeHitReactionSpec has a field the static data field oracle does not read: add its row to collectMeleeReaction");
static_assert(std::is_empty_v<dAttackGuardSimulation::StaticData>,
    "dAttackGuardSimulation::StaticData has a field the static data field oracle does not read: add its row");
static_assert(sizeof(brawlerProjectileSimulation::StaticData) == 28u,
    "brawlerProjectileSimulation::StaticData has a field the static data field oracle does not read: add its row");
static_assert(sizeof(brawlerMovementSimulation::StaticData) == 96u,
    "brawlerMovementSimulation::StaticData has a field the static data field oracle does not read: add its row");
static_assert(sizeof(brawlerRingout::StaticData) == 104u,
    "brawlerRingout::StaticData has a field the static data field oracle does not read: add its row");

template <typename Tag, typename Tag::Type Member>
struct PrivateMember
{
    friend constexpr typename Tag::Type memberPointer(Tag) { return Member; }
};

struct CircleAttackSegments
{
    using Type = unsigned int DAttackCircle::*;
    friend constexpr Type memberPointer(CircleAttackSegments);
};
struct CircleInnerRadius
{
    using Type = float DAttackCircle::*;
    friend constexpr Type memberPointer(CircleInnerRadius);
};
struct CircleOuterRadius
{
    using Type = float DAttackCircle::*;
    friend constexpr Type memberPointer(CircleOuterRadius);
};
struct CircleThickness
{
    using Type = float DAttackCircle::*;
    friend constexpr Type memberPointer(CircleThickness);
};
struct CircleOffsetWithSegmentHalf
{
    using Type = bool DAttackCircle::*;
    friend constexpr Type memberPointer(CircleOffsetWithSegmentHalf);
};
struct CircleForwardRangeMultiplier
{
    using Type = float DAttackCircle::*;
    friend constexpr Type memberPointer(CircleForwardRangeMultiplier);
};
struct SequenceAttackPoints
{
    using Type = std::vector<DAttackRadialSequencePoint> DAttackRadialSequence::*;
    friend constexpr Type memberPointer(SequenceAttackPoints);
};
struct SequenceAccelerations
{
    using Type = std::vector<float> DAttackRadialSequence::*;
    friend constexpr Type memberPointer(SequenceAccelerations);
};
struct SequenceVelocityAtPoint
{
    using Type = std::vector<float> DAttackRadialSequence::*;
    friend constexpr Type memberPointer(SequenceVelocityAtPoint);
};
struct SequenceTimeToReachZeroVelocity
{
    using Type = const float DAttackRadialSequence::*;
    friend constexpr Type memberPointer(SequenceTimeToReachZeroVelocity);
};
struct SequenceRotationAxis
{
    using Type = const glm::vec3 DAttackRadialSequence::*;
    friend constexpr Type memberPointer(SequenceRotationAxis);
};
struct SequenceFromRotationAxisToTurnAxis
{
    using Type = glm::mat4 DAttackRadialSequence::*;
    friend constexpr Type memberPointer(SequenceFromRotationAxisToTurnAxis);
};

template struct PrivateMember<CircleAttackSegments, &DAttackCircle::m_attackSegments>;
template struct PrivateMember<CircleInnerRadius, &DAttackCircle::m_innerRadius>;
template struct PrivateMember<CircleOuterRadius, &DAttackCircle::m_outerRadius>;
template struct PrivateMember<CircleThickness, &DAttackCircle::m_thickness>;
template struct PrivateMember<CircleOffsetWithSegmentHalf, &DAttackCircle::m_offsetWithSegmentHalf>;
template struct PrivateMember<CircleForwardRangeMultiplier, &DAttackCircle::m_forwardRangeMultiplier>;
template struct PrivateMember<SequenceAttackPoints, &DAttackRadialSequence::m_attackPoints>;
template struct PrivateMember<SequenceAccelerations, &DAttackRadialSequence::m_accelerations>;
template struct PrivateMember<SequenceVelocityAtPoint, &DAttackRadialSequence::m_velocityAtPoint>;
template struct PrivateMember<SequenceTimeToReachZeroVelocity, &DAttackRadialSequence::m_timeToReachZeroVelocity>;
template struct PrivateMember<SequenceRotationAxis, &DAttackRadialSequence::m_rotationAxis>;
template struct PrivateMember<SequenceFromRotationAxisToTurnAxis, &DAttackRadialSequence::m_fromRotationAxisToTurnAxis>;

struct Measured
{
    std::string path;
    char kind;
    std::uint64_t bits;
};

class Collector
{
public:
    void real(const std::string& path, float value) { add(path, 'f', std::bit_cast<std::uint32_t>(value)); }
    void integer(const std::string& path, std::uint64_t value) { add(path, 'u', value); }
    void flag(const std::string& path, bool value) { add(path, 'b', value ? 1u : 0u); }
    void count(const std::string& path, std::size_t value) { add(path, 'n', static_cast<std::uint64_t>(value)); }

    template <typename E>
    void enumerator(const std::string& path, E value)
    {
        add(path, 'e', static_cast<std::uint64_t>(static_cast<std::underlying_type_t<E>>(value)));
    }

    void vector3(const std::string& path, const glm::vec3& value)
    {
        real(path + ".x", value.x);
        real(path + ".y", value.y);
        real(path + ".z", value.z);
    }

    void reals(const std::string& path, const std::vector<float>& values)
    {
        count(path + ".size()", values.size());
        for (std::size_t i = 0; i < values.size(); ++i)
            real(path + "[" + std::to_string(i) + "]", values[i]);
    }

    const std::vector<Measured>& fields() const { return m_fields; }

private:
    void add(const std::string& path, char kind, std::uint64_t bits) { m_fields.push_back({ path, kind, bits }); }

    std::vector<Measured> m_fields;
};

void collectCircle(Collector& out, const std::string& path, const DAttackCircle& circle)
{
    out.integer(path + ".m_attackSegments", circle.*memberPointer(CircleAttackSegments{}));
    out.real(path + ".m_innerRadius", circle.*memberPointer(CircleInnerRadius{}));
    out.real(path + ".m_outerRadius", circle.*memberPointer(CircleOuterRadius{}));
    out.real(path + ".m_thickness", circle.*memberPointer(CircleThickness{}));
    out.flag(path + ".m_offsetWithSegmentHalf", circle.*memberPointer(CircleOffsetWithSegmentHalf{}));
    out.real(path + ".m_forwardRangeMultiplier", circle.*memberPointer(CircleForwardRangeMultiplier{}));
}

void collectSequence(Collector& out, const std::string& path, const DAttackRadialSequence& sequence)
{
    const std::vector<DAttackRadialSequencePoint>& points = sequence.*memberPointer(SequenceAttackPoints{});
    out.count(path + ".m_attackPoints.size()", points.size());
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const std::string row = path + ".m_attackPoints[" + std::to_string(i) + "]";
        out.real(row + ".time", points[i].time);
        out.real(row + ".angle", points[i].angle);
        out.enumerator(row + ".state", points[i].state);
    }
    out.reals(path + ".m_accelerations", sequence.*memberPointer(SequenceAccelerations{}));
    out.reals(path + ".m_velocityAtPoint", sequence.*memberPointer(SequenceVelocityAtPoint{}));
    out.real(path + ".m_timeToReachZeroVelocity", sequence.*memberPointer(SequenceTimeToReachZeroVelocity{}));
    out.vector3(path + ".m_rotationAxis", sequence.*memberPointer(SequenceRotationAxis{}));
    const glm::mat4& toTurnAxis = sequence.*memberPointer(SequenceFromRotationAxisToTurnAxis{});
    for (glm::length_t column = 0; column < 4; ++column)
        for (glm::length_t row = 0; row < 4; ++row)
            out.real(path + ".m_fromRotationAxisToTurnAxis[" + std::to_string(column) + "][" + std::to_string(row) + "]",
                toTurnAxis[column][row]);
}

void collectReaction(Collector& out, const std::string& path, const HitReactionSpec& reaction)
{
    out.enumerator(path + ".kind", reaction.kind);
    out.real(path + ".knockbackSpeed", reaction.knockbackSpeed);
    out.real(path + ".lockoutDuration", reaction.lockoutDuration);
    out.enumerator(path + ".sameTickPrecedence", reaction.sameTickPrecedence);
}

void collectMeleeReaction(Collector& out, const std::string& path, const brawlerRadial::MeleeHitReactionSpec& row)
{
    out.enumerator(path + ".kind", row.reaction.kind);
    out.real(path + ".knockbackSpeed", row.reaction.knockbackSpeed);
    out.real(path + ".lockoutDuration", row.reaction.lockoutDuration);
    out.enumerator(path + ".directionSource", row.directionSource);
    out.vector3(path + ".authoredDirection", row.authoredDirection);
    out.enumerator(path + ".sameTickPrecedence", row.reaction.sameTickPrecedence);
}

void collectProjectile(Collector& out, const std::string& path, const brawlerProjectileSimulation::StaticData& projectile)
{
    out.real(path + ".projectileSpeed", projectile.projectileSpeed);
    out.real(path + ".maxLifetime", projectile.maxLifetime);
    out.real(path + ".colliderRadius", projectile.colliderRadius);
    out.real(path + ".spawnForwardOffset", projectile.spawnForwardOffset);
    out.real(path + ".spawnHeightOffset", projectile.spawnHeightOffset);
    out.integer(path + ".indicatorPersistTicks", projectile.indicatorPersistTicks);
    out.integer(path + ".projectilePoolSize", projectile.projectilePoolSize);
}

void collectMovement(Collector& out, const std::string& path, const brawlerMovementSimulation::StaticData& movement)
{
    out.enumerator(path + ".model", movement.model);
    out.flag(path + ".drivesBody", movement.drivesBody);
    out.real(path + ".maxWalkSpeed", movement.maxWalkSpeed);
    out.real(path + ".acceleration", movement.acceleration);
    out.real(path + ".brakingDeceleration", movement.brakingDeceleration);
    out.integer(path + ".stepPeriodTicks", movement.stepPeriodTicks);
    out.real(path + ".stepSpeed", movement.stepSpeed);
    out.real(path + ".maxSlopeAngleDeg", movement.maxSlopeAngleDeg);
    out.real(path + ".cosMaxSlope", movement.cosMaxSlope);
    out.real(path + ".gravity", movement.gravity);
    out.real(path + ".terminalFallSpeed", movement.terminalFallSpeed);
    out.real(path + ".rideHeight", movement.rideHeight);
    out.real(path + ".snapDistance", movement.snapDistance);
    out.real(path + ".hoverFrequency", movement.hoverFrequency);
    out.real(path + ".hoverDampingRatio", movement.hoverDampingRatio);
    out.real(path + ".hoverMaxAccel", movement.hoverMaxAccel);
    out.real(path + ".hoverPullDownAccel", movement.hoverPullDownAccel);
    out.real(path + ".hoverStiffness", movement.hoverStiffness);
    out.real(path + ".hoverDamping", movement.hoverDamping);
    out.real(path + ".launchDecel", movement.launchDecel);
    out.real(path + ".dashSpeed", movement.dashSpeed);
    out.integer(path + ".dashTicks", movement.dashTicks);
    out.integer(path + ".dashCancelTick", movement.dashCancelTick);
    out.real(path + ".capsuleRadius", movement.capsuleRadius);
    out.real(path + ".capsuleHalfHeight", movement.capsuleHalfHeight);
}

void collectRingout(Collector& out, const std::string& path, const brawlerRingout::StaticData& ringout)
{
    out.real(path + ".killPlaneHeight", ringout.killPlaneHeight);
    out.integer(path + ".respawnDelayTicks", ringout.respawnDelayTicks);
    out.count(path + ".spawnPoints.size()", ringout.spawnPoints.size());
    for (std::size_t i = 0; i < ringout.spawnPoints.size(); ++i)
        out.vector3(path + ".spawnPoints[" + std::to_string(i) + "]", ringout.spawnPoints[i]);
}

std::vector<Measured> collect(const simulatableBrawler::StaticData& staticData)
{
    Collector out;
    collectCircle(out, "m_attackCircle", staticData.m_attackCircle);
    out.count("m_attackSequences.size()", staticData.m_attackSequences.size());
    for (std::size_t i = 0; i < staticData.m_attackSequences.size(); ++i)
        collectSequence(out, "m_attackSequences[" + std::to_string(i) + "]", staticData.m_attackSequences[i]);
    out.count("m_hitReactions.size()", staticData.m_hitReactions.size());
    for (std::size_t i = 0; i < staticData.m_hitReactions.size(); ++i)
        collectMeleeReaction(out, "m_hitReactions[" + std::to_string(i) + "]", staticData.m_hitReactions[i]);
    collectReaction(out, "m_projectileHitReaction", staticData.m_projectileHitReaction);
    collectReaction(out, "m_projectileHitOnFlinchReaction", staticData.m_projectileHitOnFlinchReaction);
    out.flag("m_attackSimulationStaticData.getAttackSequences()==&m_attackSequences",
        &staticData.m_attackSimulationStaticData.getAttackSequences() == &staticData.m_attackSequences);
    out.flag("m_attackSimulationStaticData.getAttackCircle()==&m_attackCircle",
        &staticData.m_attackSimulationStaticData.getAttackCircle() == &staticData.m_attackCircle);
    collectProjectile(out, "m_projectileStaticData", staticData.m_projectileStaticData);
    collectMovement(out, "m_movementStaticData", staticData.m_movementStaticData);
    collectRingout(out, "m_ringoutStaticData", staticData.m_ringoutStaticData);
    return out.fields();
}

std::string describe(const std::string& path, char kind, std::uint64_t bits)
{
    char text[96];
    if (kind == 'f')
        std::snprintf(text, sizeof(text), " f 0x%08llX (%.9g)", static_cast<unsigned long long>(bits),
            static_cast<double>(std::bit_cast<float>(static_cast<std::uint32_t>(bits))));
    else
        std::snprintf(text, sizeof(text), " %c %llu", kind, static_cast<unsigned long long>(bits));
    return path + text;
}

std::string escaped(const std::string& text)
{
    std::string result;
    for (const char c : text)
    {
        if (c == '"' || c == '\\')
            result += '\\';
        result += c;
    }
    return result;
}

std::string recordInl(const std::vector<Measured>& fields, const std::string& source)
{
    std::string text = "// SPDX-License-Identifier: BUSL-1.1\r\n"
                       "// docs/StaticDataFieldOracleTest-rationale.md\r\n"
                       "\r\n"
                       "#pragma once\r\n"
                       "\r\n"
                       "namespace staticDataFieldOracleData\r\n"
                       "{\r\n"
                       "\r\n";
    text += "inline constexpr const char* kSource = \"" + escaped(source) + "\";\r\n\r\n";
    text += "inline constexpr staticDataFieldOracle::Field kFields[] = {\r\n";
    for (const Measured& field : fields)
    {
        char bits[32];
        std::snprintf(bits, sizeof(bits), "0x%016llXull", static_cast<unsigned long long>(field.bits));
        text += "    { \"" + escaped(field.path) + "\", '" + field.kind + "', " + bits + " },\r\n";
    }
    text += "};\r\n\r\n} // namespace staticDataFieldOracleData\r\n";
    return text;
}

std::optional<std::string> environmentValue(const char* name)
{
#if defined(_MSC_VER)
    char* value = nullptr;
    std::size_t length = 0;
    if (_dupenv_s(&value, &length, name) != 0 || value == nullptr)
        return std::nullopt;
    std::string text(value);
    std::free(value);
    return text;
#else
    const char* value = std::getenv(name);
    return value != nullptr ? std::optional<std::string>(value) : std::nullopt;
#endif
}

#if OG_STATIC_DATA_FIELD_ORACLE_RECORDED
std::span<const Field> recorded() { return staticDataFieldOracleData::kFields; }
#else
std::span<const Field> recorded() { return {}; }
#endif

} // namespace staticDataFieldOracle
} // namespace

TEST_CASE("SimulatableBrawler.StaticDataFieldOracle.EveryFieldIsTheRecordedBits", "[SimulatableBrawler][StaticDataFieldOracle]")
{
    using namespace staticDataFieldOracle;
    const std::span<const Field> expected = recorded();
    REQUIRE_FALSE(expected.empty());
    const simulatableBrawler::StaticData staticData;
    const std::vector<Measured> fields = collect(staticData);
    CHECK(fields.size() == expected.size());
    const std::size_t shared = fields.size() < expected.size() ? fields.size() : expected.size();
    for (std::size_t i = 0; i < shared; ++i)
        CHECK(describe(fields[i].path, fields[i].kind, fields[i].bits) == describe(expected[i].path, expected[i].kind, expected[i].bits));
}

TEST_CASE("SimulatableBrawler.StaticDataFieldOracle.Record", "[.StaticDataFieldOracleRecord]")
{
    using namespace staticDataFieldOracle;
    const std::optional<std::string> outDirectory = environmentValue("OG_GOLDEN_OUT");
    REQUIRE(outDirectory.has_value());
    const std::string source = environmentValue("OG_GOLDEN_SOURCE").value_or("unknown");

    const simulatableBrawler::StaticData staticData;
    const std::vector<Measured> fields = collect(staticData);
    const simulatableBrawler::StaticData again;
    const std::vector<Measured> repeat = collect(again);
    REQUIRE(repeat.size() == fields.size());
    for (std::size_t i = 0; i < fields.size(); ++i)
        REQUIRE(describe(repeat[i].path, repeat[i].kind, repeat[i].bits) == describe(fields[i].path, fields[i].kind, fields[i].bits));

    const std::string inl = recordInl(fields, source);
    std::ofstream file(*outDirectory + "/StaticDataFieldOracle.inl", std::ios::binary | std::ios::trunc);
    file.write(inl.data(), static_cast<std::streamsize>(inl.size()));
    REQUIRE(static_cast<bool>(file));
    std::printf("[StaticDataFieldOracle.record] fields=%zu inlBytes=%zu source=%s\n", fields.size(), inl.size(), source.c_str());
}

#endif
