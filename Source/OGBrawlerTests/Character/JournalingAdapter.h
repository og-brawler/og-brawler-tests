#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/JournalingAdapter-rationale.md

#include "OGSimulation/BodyId.h"
#include "OGSimulation/PhysicsBodyAdapter.h"
#include "OGSimulation/PhysicsBodyState.h"
#include "OGSimulation/QueryGeometry.h"
#include "OGSimulation/SpatialQueryAdapter.h"
#include "OGSimulation/SpatialQueryResult.h"

#include "glm/glm.hpp"
#include "glm/gtc/quaternion.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace callJournal
{

enum class Op : std::uint8_t
{
    GetBodyTransform,
    SetBodyTransform,
    SetBodyPose,
    AddBodyTorque,
    SetBodyAngularVelocity,
    SetBodyLinearVelocity,
    AddBodyAcceleration,
    AddBodyVelocityChange,
    GetBodyInertiaTensor,
    CaptureBodyState,
    Overlap,
    Sweep,
    SetVolumeParentTransform,
    EnableShape,
    DisableShape,
};

inline constexpr std::array<std::string_view, 15> kOpNames = { "getBodyTransform", "setBodyTransform", "setBodyPose", "addBodyTorque",
    "setBodyAngularVelocity", "setBodyLinearVelocity", "addBodyAcceleration", "addBodyVelocityChange", "getBodyInertiaTensor",
    "captureBodyState", "overlap", "sweep", "setVolumeParentTransform", "enableShape", "disableShape" };

static_assert(kOpNames.size() == static_cast<std::size_t>(Op::DisableShape) + 1u, "callJournal::kOpNames names every Op, in order");

inline constexpr std::uint32_t kNoBody = 0xFFFFFFFFu;

constexpr bool argsAreIds(Op op)
{
    return op == Op::Overlap;
}

struct Entry
{
    std::uint32_t tick = 0;
    Op op = Op::GetBodyTransform;
    std::uint32_t body = kNoBody;
    std::uint32_t argBegin = 0;
    std::uint32_t argCount = 0;
};

struct Fnv1a64
{
    std::uint64_t value = 0xCBF29CE484222325ull;

    void add(std::uint32_t word)
    {
        for (std::uint32_t shift = 0; shift < 32u; shift += 8u)
        {
            value ^= static_cast<std::uint8_t>(word >> shift);
            value *= 0x00000100000001B3ull;
        }
    }
};

class Journal
{
public:
    void beginTick(std::uint32_t tick) { m_tick = tick; }
    std::uint32_t tick() const { return m_tick; }

    void begin(Op op, std::uint32_t body)
    {
        m_entries.push_back(Entry{ m_tick, op, body, static_cast<std::uint32_t>(m_args.size()), 0u });
    }

    void addWord(std::uint32_t word)
    {
        m_args.push_back(word);
        ++m_entries.back().argCount;
    }

    void add(float value) { addWord(std::bit_cast<std::uint32_t>(value)); }

    void add(const glm::vec3& value)
    {
        for (glm::length_t index = 0; index < 3; ++index)
            add(value[index]);
    }

    void add(const glm::quat& value)
    {
        add(value.x);
        add(value.y);
        add(value.z);
        add(value.w);
    }

    void add(const glm::mat4& value)
    {
        for (glm::length_t column = 0; column < 4; ++column)
            for (glm::length_t row = 0; row < 4; ++row)
                add(value[column][row]);
    }

    std::span<const Entry> entries() const { return m_entries; }
    std::span<const std::uint32_t> argsOf(const Entry& entry) const
    {
        return std::span<const std::uint32_t>(m_args).subspan(entry.argBegin, entry.argCount);
    }

    void hashEntry(Fnv1a64& hash, const Entry& entry) const
    {
        hash.add(entry.tick);
        hash.add(static_cast<std::uint32_t>(entry.op));
        hash.add(entry.body);
        hash.add(entry.argCount);
        for (const std::uint32_t word : argsOf(entry))
            hash.add(word);
    }

    std::string describe(const Entry& entry) const
    {
        std::string text = "tick=" + std::to_string(entry.tick) + " op=" + std::string(kOpNames[static_cast<std::size_t>(entry.op)])
            + " body=" + (entry.body == kNoBody ? std::string("none") : std::to_string(entry.body)) + " args=[";
        bool first = true;
        for (const std::uint32_t word : argsOf(entry))
        {
            char buffer[48];
            if (argsAreIds(entry.op))
                std::snprintf(buffer, sizeof(buffer), "%u", word);
            else
                std::snprintf(buffer, sizeof(buffer), "%.9g(0x%08X)", double(std::bit_cast<float>(word)), word);
            text += (first ? "" : ", ") + std::string(buffer);
            first = false;
        }
        return text + "]";
    }

private:
    std::uint32_t m_tick = 0;
    std::vector<Entry> m_entries;
    std::vector<std::uint32_t> m_args;
};

struct TickPin
{
    std::uint32_t entries = 0;
    std::uint64_t hash = 0;
};

inline std::vector<TickPin> tickChain(const Journal& journal, std::uint32_t lastTick)
{
    std::vector<TickPin> chain(lastTick + 1u);
    Fnv1a64 hash;
    std::size_t next = 0;
    const std::span<const Entry> entries = journal.entries();
    for (std::uint32_t tick = 0; tick <= lastTick; ++tick)
    {
        hash.add(tick);
        for (; next < entries.size() && entries[next].tick == tick; ++next)
        {
            journal.hashEntry(hash, entries[next]);
            ++chain[tick].entries;
        }
        chain[tick].hash = hash.value;
    }
    return chain;
}

template <PhysicsBodyAdapter InnerT>
class JournalingPhysicsAdapter
{
public:
    JournalingPhysicsAdapter(InnerT& inner, Journal& journal) : m_inner(&inner), m_journal(&journal) {}

    glm::mat4 getBodyTransform(BodyId bodyId) const
    {
        m_journal->begin(Op::GetBodyTransform, bodyId.value);
        return m_inner->getBodyTransform(bodyId);
    }

    void setBodyTransform(BodyId bodyId, const glm::mat4& transform)
    {
        m_journal->begin(Op::SetBodyTransform, bodyId.value);
        m_journal->add(transform);
        m_inner->setBodyTransform(bodyId, transform);
    }

    void setBodyPose(BodyId bodyId, const glm::vec3& position, const glm::quat& rotation)
        requires PhysicsBodyPoseWriter<InnerT>
    {
        m_journal->begin(Op::SetBodyPose, bodyId.value);
        m_journal->add(position);
        m_journal->add(rotation);
        m_inner->setBodyPose(bodyId, position, rotation);
    }

    void addBodyTorque(BodyId bodyId, const glm::vec3& torque)
    {
        m_journal->begin(Op::AddBodyTorque, bodyId.value);
        m_journal->add(torque);
        m_inner->addBodyTorque(bodyId, torque);
    }

    void setBodyAngularVelocity(BodyId bodyId, const glm::vec3& velocity)
    {
        m_journal->begin(Op::SetBodyAngularVelocity, bodyId.value);
        m_journal->add(velocity);
        m_inner->setBodyAngularVelocity(bodyId, velocity);
    }

    void setBodyLinearVelocity(BodyId bodyId, const glm::vec3& velocity)
    {
        m_journal->begin(Op::SetBodyLinearVelocity, bodyId.value);
        m_journal->add(velocity);
        m_inner->setBodyLinearVelocity(bodyId, velocity);
    }

    void addBodyAcceleration(BodyId bodyId, const glm::vec3& acceleration)
    {
        m_journal->begin(Op::AddBodyAcceleration, bodyId.value);
        m_journal->add(acceleration);
        m_inner->addBodyAcceleration(bodyId, acceleration);
    }

    void addBodyVelocityChange(BodyId bodyId, const glm::vec3& velocityChange)
    {
        m_journal->begin(Op::AddBodyVelocityChange, bodyId.value);
        m_journal->add(velocityChange);
        m_inner->addBodyVelocityChange(bodyId, velocityChange);
    }

    glm::vec3 getBodyInertiaTensor(BodyId bodyId) const
    {
        m_journal->begin(Op::GetBodyInertiaTensor, bodyId.value);
        return m_inner->getBodyInertiaTensor(bodyId);
    }

    PhysicsBodyState captureBodyState(BodyId bodyId) const
    {
        m_journal->begin(Op::CaptureBodyState, bodyId.value);
        return m_inner->captureBodyState(bodyId);
    }

private:
    InnerT* m_inner;
    Journal* m_journal;
};

template <SpatialQueryAdapter InnerT>
class JournalingQueryAdapter
{
public:
    JournalingQueryAdapter(InnerT& inner, Journal& journal) : m_inner(&inner), m_journal(&journal) {}

    SpatialQueryReport overlap(const std::vector<QueryVolumeId>& volumeIds)
    {
        m_journal->begin(Op::Overlap, kNoBody);
        for (const QueryVolumeId volumeId : volumeIds)
            m_journal->addWord(volumeId.value);
        return m_inner->overlap(volumeIds);
    }

    SweepHit sweep(QueryVolumeId volumeId, const glm::mat4& transform, const glm::vec3& delta)
    {
        m_journal->begin(Op::Sweep, volumeId.value);
        m_journal->add(transform);
        m_journal->add(delta);
        return m_inner->sweep(volumeId, transform, delta);
    }

    void setVolumeParentTransform(QueryVolumeId volumeId, const glm::mat4& transform)
    {
        m_journal->begin(Op::SetVolumeParentTransform, volumeId.value);
        m_journal->add(transform);
        m_inner->setVolumeParentTransform(volumeId, transform);
    }

    void enableShape(ShapeId shapeId)
    {
        m_journal->begin(Op::EnableShape, shapeId.value);
        m_inner->enableShape(shapeId);
    }

    void disableShape(ShapeId shapeId)
    {
        m_journal->begin(Op::DisableShape, shapeId.value);
        m_inner->disableShape(shapeId);
    }

private:
    InnerT* m_inner;
    Journal* m_journal;
};

template <PhysicsBodyAdapter PhysT, SpatialQueryAdapter QueryT>
struct JournalingAdapter
{
    JournalingAdapter(PhysT& realPhysics, QueryT& realQuery) : physics(realPhysics, journal), query(realQuery, journal) {}
    JournalingAdapter(const JournalingAdapter&) = delete;
    JournalingAdapter& operator=(const JournalingAdapter&) = delete;

    Journal journal;
    JournalingPhysicsAdapter<PhysT> physics;
    JournalingQueryAdapter<QueryT> query;
};

} // namespace callJournal
