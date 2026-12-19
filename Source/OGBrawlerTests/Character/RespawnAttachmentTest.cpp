// SPDX-License-Identifier: BUSL-1.1
// docs/RespawnAttachmentTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#if __has_include("OGSimulationJolt/JoltWorld.h")
#include "JournalingAdapter.h"
#include "JournalingScene.h"

#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
#include "OGBrawler/BrawlerRingoutSimulation.h"
#include "OGBrawler/Guard/DAttackGuardSimulation.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace
{
namespace respawnAttachment
{

using callJournal::FlatScenario;

inline constexpr unsigned int kRespawnCharacter = goldenTraceScenario::kCharacterB;
inline constexpr std::uint32_t kRespawnTick = 355u;
inline constexpr unsigned int kNormalTickCharacter = goldenTraceScenario::kCharacterB;
inline constexpr std::uint32_t kNormalTick = 180u;

struct Bodies
{
    BodyId weapon;
    BodyId guard;
    BodyId capsule;
    glm::vec3 weaponOffset{ 0.f };
    glm::vec3 guardOffset{ 0.f };
};

struct Observation
{
    std::uint32_t tick = 0;
    unsigned int character = 0;
    glm::vec3 capsuleAtStart{ 0.f };
    bool respawnDue = false;
    bool teleportPending = false;
    std::optional<glm::vec3> weaponAttach;
    std::optional<glm::vec3> guardAttach;
    std::optional<glm::vec3> firstCapsuleWrite;
    std::optional<glm::vec3> lastCapsuleWrite;
    Bodies bodies;
};

Bodies bodiesOf(const SimulatableBrawler& brawler)
{
    const auto& physics = brawler.getPhysicsComposite();
    const auto& weapon = physics.get<dAttackRadialSimulation::PhysicsDeclaration>().bindings;
    const auto& guard = physics.get<dAttackGuardSimulation::PhysicsDeclaration>().bindings;
    const auto& capsule = physics.get<brawlerMovementSimulation::PhysicsDeclaration>().bindings;
    return Bodies{ weapon.ownBodyId, guard.ownBodyId, capsule.ownBodyId, weapon.attachmentOffset, guard.attachmentOffset };
}

glm::vec3 translationOf(std::span<const std::uint32_t> matrixWords)
{
    return glm::vec3(std::bit_cast<float>(matrixWords[12]), std::bit_cast<float>(matrixWords[13]), std::bit_cast<float>(matrixWords[14]));
}

void noteWrites(const callJournal::Journal& journal, std::size_t firstEntry, Observation& observation)
{
    const std::span<const callJournal::Entry> entries = journal.entries();
    for (std::size_t index = firstEntry; index < entries.size(); ++index)
    {
        const callJournal::Entry& entry = entries[index];
        if (entry.op != callJournal::Op::SetBodyTransform)
            continue;
        const glm::vec3 translation = translationOf(journal.argsOf(entry));
        if (entry.body == observation.bodies.weapon.value && !observation.weaponAttach.has_value())
            observation.weaponAttach = translation;
        if (entry.body == observation.bodies.guard.value && !observation.guardAttach.has_value())
            observation.guardAttach = translation;
        if (entry.body == observation.bodies.capsule.value)
        {
            if (!observation.firstCapsuleWrite.has_value())
                observation.firstCapsuleWrite = translation;
            observation.lastCapsuleWrite = translation;
        }
    }
}

std::vector<Observation> observeFlatScenario()
{
    std::vector<Observation> observations;
    callJournal::Scene<FlatScenario> scene;
    for (std::uint32_t tick = 1u; tick <= FlatScenario::kScenarioTicks; ++tick)
    {
        const std::size_t firstEntry = scene.journaling.journal.entries().size();
        const std::size_t firstObservation = observations.size();
        for (const goldenTraceScene::Character& character : FlatScenario::characters())
        {
            const SimulatableBrawler& brawler = scene.storage.get<SimulatableBrawler>(character.id);
            const auto& state = brawler.getAllState().getState();
            Observation observation;
            observation.tick = tick;
            observation.character = character.id;
            observation.bodies = bodiesOf(brawler);
            observation.capsuleAtStart = glm::vec3(scene.bodies.getBodyTransform(observation.bodies.capsule)[3]);
            observation.respawnDue = brawlerRingout::respawnIsDue(state.get<brawlerRingout::State>(), tick);
            observation.teleportPending = state.get<brawlerMovementSimulation::InitialConditions>().teleportPending != 0u;
            observations.push_back(observation);
        }
        scene.step(tick);
        for (std::size_t index = firstObservation; index < observations.size(); ++index)
            noteWrites(scene.journaling.journal, firstEntry, observations[index]);
    }
    return observations;
}

bool sameBits(const glm::vec3& first, const glm::vec3& second)
{
    return std::bit_cast<std::uint32_t>(first.x) == std::bit_cast<std::uint32_t>(second.x)
        && std::bit_cast<std::uint32_t>(first.y) == std::bit_cast<std::uint32_t>(second.y)
        && std::bit_cast<std::uint32_t>(first.z) == std::bit_cast<std::uint32_t>(second.z);
}

std::string text(const std::optional<glm::vec3>& value)
{
    if (!value.has_value())
        return "none";
    char buffer[160];
    std::snprintf(buffer, sizeof(buffer), "(%.9g, %.9g, %.9g | 0x%08X 0x%08X 0x%08X)", double(value->x), double(value->y), double(value->z),
        std::bit_cast<std::uint32_t>(value->x), std::bit_cast<std::uint32_t>(value->y), std::bit_cast<std::uint32_t>(value->z));
    return buffer;
}

void print(const char* label, const Observation& observation)
{
    std::printf("[RespawnAttachment.%s] tick=%u character=%u respawnDue=%d teleportPending=%d capsuleAtStart=%s firstCapsuleWrite=%s "
                "lastCapsuleWrite=%s\n",
        label, observation.tick, observation.character, observation.respawnDue ? 1 : 0, observation.teleportPending ? 1 : 0,
        text(observation.capsuleAtStart).c_str(), text(observation.firstCapsuleWrite).c_str(), text(observation.lastCapsuleWrite).c_str());
    std::printf("[RespawnAttachment.%s] tick=%u weaponAttach=%s expected=%s guardAttach=%s expected=%s\n", label, observation.tick,
        text(observation.weaponAttach).c_str(), text(observation.capsuleAtStart + observation.bodies.weaponOffset).c_str(),
        text(observation.guardAttach).c_str(), text(observation.capsuleAtStart + observation.bodies.guardOffset).c_str());
}

const Observation* find(const std::vector<Observation>& observations, std::uint32_t tick, unsigned int character)
{
    for (const Observation& observation : observations)
        if (observation.tick == tick && observation.character == character)
            return &observation;
    return nullptr;
}

void checkAttachesAtTheCapsuleAtStart(const Observation& observation)
{
    REQUIRE(observation.weaponAttach.has_value());
    REQUIRE(observation.guardAttach.has_value());
    CHECK(sameBits(*observation.weaponAttach, observation.capsuleAtStart + observation.bodies.weaponOffset));
    CHECK(sameBits(*observation.guardAttach, observation.capsuleAtStart + observation.bodies.guardOffset));
}

} // namespace respawnAttachment
} // namespace

TEST_CASE("SimulatableBrawler.RespawnAttachment.TheRespawnTickAttachesAtThePreTeleportCapsule", "[SimulatableBrawler][RespawnAttachment]")
{
    using namespace respawnAttachment;
    const std::vector<Observation> observations = observeFlatScenario();

    std::vector<const Observation*> respawns;
    for (const Observation& observation : observations)
        if (observation.respawnDue)
            respawns.push_back(&observation);
    for (const Observation* respawn : respawns)
        print("respawn", *respawn);
    REQUIRE(respawns.size() == 1u);
    const Observation& respawn = *respawns.front();
    CHECK(respawn.character == kRespawnCharacter);
    CHECK(respawn.tick == kRespawnTick);

    REQUIRE(respawn.firstCapsuleWrite.has_value());
    REQUIRE(sameBits(*respawn.firstCapsuleWrite, goldenTraceScenario::kRespawnB));
    REQUIRE(glm::length(respawn.capsuleAtStart - goldenTraceScenario::kRespawnB) > 1.f);
    checkAttachesAtTheCapsuleAtStart(respawn);
}

TEST_CASE("SimulatableBrawler.RespawnAttachment.ANormalTickAttachesAtTheCapsule", "[SimulatableBrawler][RespawnAttachment]")
{
    using namespace respawnAttachment;
    const std::vector<Observation> observations = observeFlatScenario();

    const Observation* normal = find(observations, kNormalTick, kNormalTickCharacter);
    const Observation* previous = find(observations, kNormalTick - 1u, kNormalTickCharacter);
    REQUIRE(normal != nullptr);
    REQUIRE(previous != nullptr);
    print("normal", *normal);
    REQUIRE(!normal->respawnDue);
    REQUIRE(!normal->teleportPending);
    REQUIRE(!sameBits(normal->capsuleAtStart, previous->capsuleAtStart));
    REQUIRE(normal->firstCapsuleWrite.has_value());
    CHECK(sameBits(*normal->firstCapsuleWrite, *normal->lastCapsuleWrite));
    CHECK(sameBits(*normal->lastCapsuleWrite, normal->capsuleAtStart));
    checkAttachesAtTheCapsuleAtStart(*normal);

    std::uint32_t normalTicks = 0;
    std::uint32_t capsuleWritesMoved = 0;
    std::uint32_t weaponAttachMismatches = 0;
    std::uint32_t guardAttachMismatches = 0;
    for (const Observation& observation : observations)
    {
        if (observation.respawnDue || observation.teleportPending)
            continue;
        ++normalTicks;
        capsuleWritesMoved += observation.lastCapsuleWrite.has_value() && !sameBits(*observation.lastCapsuleWrite, observation.capsuleAtStart)
            ? 1u : 0u;
        weaponAttachMismatches += !observation.weaponAttach.has_value()
                || !sameBits(*observation.weaponAttach, observation.capsuleAtStart + observation.bodies.weaponOffset)
            ? 1u : 0u;
        guardAttachMismatches += !observation.guardAttach.has_value()
                || !sameBits(*observation.guardAttach, observation.capsuleAtStart + observation.bodies.guardOffset)
            ? 1u : 0u;
    }
    std::printf("[RespawnAttachment.everyNormalTick] characterTicks=%u capsuleWritesMoved=%u weaponAttachMismatches=%u guardAttachMismatches=%u\n",
        normalTicks, capsuleWritesMoved, weaponAttachMismatches, guardAttachMismatches);
    CHECK(normalTicks == 2u * FlatScenario::kScenarioTicks - 3u);
    CHECK(capsuleWritesMoved == 0u);
    CHECK(weaponAttachMismatches == 0u);
    CHECK(guardAttachMismatches == 0u);
}

#endif
#endif
