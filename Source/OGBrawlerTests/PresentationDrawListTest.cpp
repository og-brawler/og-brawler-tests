// SPDX-License-Identifier: BUSL-1.1
// docs/PresentationDrawListTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "OGBrawler/Presentation/BrawlerPresentation.h"
#include "OGBrawler/Presentation/VizDrawList.h"

#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGBrawler/Attacks/Radial/DAttackDirectionClassifier.h"
#include "OGBrawler/Attack/AttackId.h"
#include "OGSimulation/QueryGeometry.h"
#include "OGSimulation/SimTrig.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SpatialQueryResult.h"
#include "OGSimulation/SurfaceFrame.h"

#include "PresentationDrawListGroups.h"

#include "glm/geometric.hpp"
#include "glm/gtc/matrix_transform.hpp"
#include "glm/gtc/quaternion.hpp"
#include "glm/mat3x3.hpp"
#include "glm/mat4x4.hpp"
#include "glm/trigonometric.hpp"
#include "glm/vec2.hpp"
#include "glm/vec3.hpp"

#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#if defined(UE_MODULE_NAME)
#include "HAL/MemoryBase.h"
#define OG_PRESENTATION_DRAW_LIST_TEST_COUNTS_ENGINE_ALLOCATIONS 1
#else
#define OG_PRESENTATION_DRAW_LIST_TEST_COUNTS_ENGINE_ALLOCATIONS 0
#endif

namespace presentationDrawListTest
{

using vizDrawList::VizOp;

constexpr float kFrameSeconds = 1.f / 60.f;
constexpr unsigned int kOwnKey = 3u;
constexpr glm::vec3 kRoot = glm::vec3(-0.35f, 0.42f, -1.2f);
const glm::vec3 kThirtyDegreeNormal(0.f, std::cos(glm::radians(30.f)), std::sin(glm::radians(30.f)));

struct Call
{
    VizOp op = VizOp::Line;
    std::vector<std::uint32_t> words;
};

struct Recording
{
    std::vector<Call> calls;
};

void pushFloat(std::vector<std::uint32_t>& words, float value)
{
    words.push_back(std::bit_cast<std::uint32_t>(value));
}

void pushVec(std::vector<std::uint32_t>& words, const glm::vec3& v)
{
    pushFloat(words, v.x);
    pushFloat(words, v.y);
    pushFloat(words, v.z);
}

std::uint32_t packColor(const vizPalette::Srgb8Color& color)
{
    return static_cast<std::uint32_t>(color.r) | (static_cast<std::uint32_t>(color.g) << 8u)
        | (static_cast<std::uint32_t>(color.b) << 16u) | (static_cast<std::uint32_t>(color.a) << 24u);
}

vizPalette::Srgb8Color drawnColor(unsigned int colorId, unsigned int alpha)
{
    vizPalette::Srgb8Color color = vizPalette::vizColor(colorId);
    color.a = static_cast<std::uint8_t>(alpha);
    return color;
}

std::vector<glm::vec3> oracleArcPoints(const glm::vec3& center, const glm::vec3& direction, float radius, float halfAngle)
{
    const glm::vec3 along = glm::normalize(direction);
    const glm::vec3 axis = simFrame::kTurnAxis;
    const glm::vec3 across = glm::cross(axis, along);
    const float axial = glm::dot(axis, along);
    std::vector<glm::vec3> points;
    for (int segment = 0; segment <= 10; ++segment)
    {
        const float angle = -halfAngle + (halfAngle * 2.f / 10.f) * static_cast<float>(segment);
        const simTrig::SinCos sc = simTrig::sinCos(angle);
        points.push_back(center + (along * sc.cos + across * sc.sin + axis * (axial * (1.f - sc.cos))) * radius);
    }
    return points;
}

struct RecordingRenderer
{
    Recording* recording = nullptr;

    void drawLine(const glm::vec3& start, const glm::vec3& end, unsigned int colorId, float thickness) const
    {
        Call call{VizOp::Line, {}};
        pushVec(call.words, start);
        pushVec(call.words, end);
        call.words.push_back(colorId);
        pushFloat(call.words, thickness);
        call.words.push_back(packColor(drawnColor(colorId, 255u)));
        recording->calls.push_back(call);
    }
    void drawCircleArc(const glm::vec3& center, const glm::vec3& direction, float radius, float halfAngle, unsigned int colorId,
        float thickness) const
    {
        Call call{VizOp::CircleArc, {}};
        pushVec(call.words, center);
        pushVec(call.words, direction);
        pushFloat(call.words, radius);
        pushFloat(call.words, halfAngle);
        call.words.push_back(colorId);
        pushFloat(call.words, thickness);
        call.words.push_back(packColor(drawnColor(colorId, 255u)));
        const std::vector<glm::vec3> points = oracleArcPoints(center, direction, radius, halfAngle);
        call.words.push_back(static_cast<std::uint32_t>(points.size() - 1u));
        for (std::size_t i = 1; i < points.size(); ++i)
        {
            pushVec(call.words, points[i - 1]);
            pushVec(call.words, points[i]);
        }
        recording->calls.push_back(call);
    }
    void drawTriangle(const glm::vec3& one, const glm::vec3& two, const glm::vec3& three, unsigned int colorId) const
    {
        Call call{VizOp::Triangle, {}};
        for (const glm::vec3& vertex : {one, two, three})
        {
            pushVec(call.words, vertex);
            call.words.push_back(packColor(drawnColor(colorId, 255u)));
        }
        for (std::uint32_t index : {0u, 1u, 2u})
            call.words.push_back(index);
        call.words.push_back(colorId);
        call.words.push_back(packColor(drawnColor(colorId, 255u)));
        recording->calls.push_back(call);
    }
    void drawMesh(const std::vector<glm::vec3>& vertices, const std::vector<unsigned int>& indices, unsigned int colorId,
        unsigned int alpha = 150u) const
    {
        Call call{VizOp::Mesh, {}};
        call.words.push_back(static_cast<std::uint32_t>(vertices.size()));
        for (const glm::vec3& vertex : vertices)
        {
            pushVec(call.words, vertex);
            call.words.push_back(packColor(drawnColor(colorId, alpha)));
        }
        call.words.push_back(static_cast<std::uint32_t>(indices.size()));
        for (const unsigned int index : indices)
            call.words.push_back(index);
        call.words.push_back(colorId);
        call.words.push_back(alpha);
        call.words.push_back(packColor(drawnColor(colorId, alpha)));
        recording->calls.push_back(call);
    }
    void drawSphere(const glm::vec3& position, float radius, unsigned int colorId, float lifetime = -1.f) const
    {
        Call call{VizOp::Sphere, {}};
        pushVec(call.words, position);
        pushFloat(call.words, radius);
        call.words.push_back(colorId);
        pushFloat(call.words, lifetime);
        call.words.push_back(packColor(drawnColor(colorId, 255u)));
        recording->calls.push_back(call);
    }
    void drawPoint(const glm::vec3& point) const
    {
        Call call{VizOp::Point, {}};
        pushVec(call.words, point);
        recording->calls.push_back(call);
    }
    void drawSolidBox(const glm::vec3& position, const glm::mat3& rotation, const glm::vec3& extents, unsigned int colorId) const
    {
        Call call{VizOp::SolidBox, {}};
        pushVec(call.words, position);
        for (int column = 0; column < 3; ++column)
            pushVec(call.words, rotation[column]);
        pushVec(call.words, extents);
        call.words.push_back(colorId);
        call.words.push_back(packColor(drawnColor(colorId, 255u)));
        recording->calls.push_back(call);
    }
};

template <typename AllocatorT>
Recording decode(const vizDrawList::BasicVizDrawList<AllocatorT>& list)
{
    Recording out;
    for (const vizDrawList::VizCommand& command : list.commands())
    {
        Call call{command.op, {}};
        switch (command.op)
        {
        case VizOp::Line:
        {
            const vizDrawList::VizLine& line = list.lines()[command.index];
            pushVec(call.words, line.start);
            pushVec(call.words, line.end);
            call.words.push_back(line.colorId);
            pushFloat(call.words, line.thickness);
            call.words.push_back(packColor(line.color));
            break;
        }
        case VizOp::CircleArc:
        {
            const vizDrawList::VizArc& arc = list.arcs()[command.index];
            pushVec(call.words, arc.center);
            pushVec(call.words, arc.direction);
            pushFloat(call.words, arc.radius);
            pushFloat(call.words, arc.halfAngle);
            call.words.push_back(arc.colorId);
            pushFloat(call.words, arc.thickness);
            call.words.push_back(packColor(arc.color));
            call.words.push_back(arc.lineCount);
            for (const vizDrawList::VizLine& line : list.lines().subspan(arc.firstLine, arc.lineCount))
            {
                pushVec(call.words, line.start);
                pushVec(call.words, line.end);
            }
            break;
        }
        case VizOp::Triangle:
        case VizOp::Mesh:
        {
            const vizDrawList::VizBatch& batch = list.batches()[command.index];
            if (command.op == VizOp::Mesh)
                call.words.push_back(batch.vertexCount);
            for (const vizDrawList::VizVertex& vertex : list.vertices().subspan(batch.firstVertex, batch.vertexCount))
            {
                pushVec(call.words, vertex.position);
                call.words.push_back(packColor(vertex.color));
            }
            if (command.op == VizOp::Mesh)
                call.words.push_back(batch.indexCount);
            for (const std::uint32_t index : list.indices().subspan(batch.firstIndex, batch.indexCount))
                call.words.push_back(index - batch.firstVertex);
            call.words.push_back(batch.colorId);
            if (command.op == VizOp::Mesh)
                call.words.push_back(batch.color.a);
            call.words.push_back(packColor(batch.color));
            break;
        }
        case VizOp::Sphere:
        {
            const vizDrawList::VizSphere& sphere = list.spheres()[command.index];
            pushVec(call.words, sphere.center);
            pushFloat(call.words, sphere.radius);
            call.words.push_back(sphere.colorId);
            pushFloat(call.words, sphere.lifetime);
            call.words.push_back(packColor(sphere.color));
            break;
        }
        case VizOp::Point:
            pushVec(call.words, list.points()[command.index].position);
            break;
        case VizOp::SolidBox:
        {
            const vizDrawList::VizBox& box = list.boxes()[command.index];
            pushVec(call.words, box.position);
            for (int column = 0; column < 3; ++column)
                pushVec(call.words, box.rotation[column]);
            pushVec(call.words, box.extents);
            call.words.push_back(box.colorId);
            call.words.push_back(packColor(box.color));
            break;
        }
        }
        out.calls.push_back(call);
    }
    return out;
}

struct FnvHash
{
    std::uint64_t value = 0xcbf29ce484222325ull;
    void mix(std::uint32_t word)
    {
        for (int byte = 0; byte < 4; ++byte)
        {
            value ^= (word >> (8 * byte)) & 0xffu;
            value *= 0x100000001b3ull;
        }
    }
    void mixFloat(float word) { mix(std::bit_cast<std::uint32_t>(word)); }
    void mixVec(const glm::vec3& v)
    {
        mixFloat(v.x);
        mixFloat(v.y);
        mixFloat(v.z);
    }
};

template <typename AllocatorT>
std::uint64_t hashOfList(const vizDrawList::BasicVizDrawList<AllocatorT>& list)
{
    FnvHash hash;
    hash.mix(static_cast<std::uint32_t>(list.commands().size()));
    for (const vizDrawList::VizCommand& command : list.commands())
    {
        hash.mix(static_cast<std::uint32_t>(command.op));
        hash.mix(command.owner);
        hash.mix(command.index);
    }
    hash.mix(static_cast<std::uint32_t>(list.vertices().size()));
    for (const vizDrawList::VizVertex& vertex : list.vertices())
    {
        hash.mixVec(vertex.position);
        hash.mix(packColor(vertex.color));
    }
    hash.mix(static_cast<std::uint32_t>(list.indices().size()));
    for (const std::uint32_t index : list.indices())
        hash.mix(index);
    hash.mix(static_cast<std::uint32_t>(list.lines().size()));
    for (const vizDrawList::VizLine& line : list.lines())
    {
        hash.mixVec(line.start);
        hash.mixVec(line.end);
        hash.mixFloat(line.thickness);
        hash.mix(line.colorId);
        hash.mix(packColor(line.color));
    }
    hash.mix(static_cast<std::uint32_t>(list.arcs().size()));
    for (const vizDrawList::VizArc& arc : list.arcs())
    {
        hash.mixVec(arc.center);
        hash.mixVec(arc.direction);
        hash.mixFloat(arc.radius);
        hash.mixFloat(arc.halfAngle);
        hash.mixFloat(arc.thickness);
        hash.mix(arc.colorId);
        hash.mix(packColor(arc.color));
        hash.mix(arc.firstLine);
        hash.mix(arc.lineCount);
    }
    hash.mix(static_cast<std::uint32_t>(list.batches().size()));
    for (const vizDrawList::VizBatch& batch : list.batches())
    {
        hash.mix(batch.firstVertex);
        hash.mix(batch.vertexCount);
        hash.mix(batch.firstIndex);
        hash.mix(batch.indexCount);
        hash.mix(batch.colorId);
        hash.mix(packColor(batch.color));
    }
    hash.mix(static_cast<std::uint32_t>(list.spheres().size()));
    for (const vizDrawList::VizSphere& sphere : list.spheres())
    {
        hash.mixVec(sphere.center);
        hash.mixFloat(sphere.radius);
        hash.mix(sphere.colorId);
        hash.mixFloat(sphere.lifetime);
        hash.mix(packColor(sphere.color));
    }
    hash.mix(static_cast<std::uint32_t>(list.points().size()));
    for (const vizDrawList::VizPoint& point : list.points())
        hash.mixVec(point.position);
    hash.mix(static_cast<std::uint32_t>(list.boxes().size()));
    for (const vizDrawList::VizBox& box : list.boxes())
    {
        hash.mixVec(box.position);
        for (int column = 0; column < 3; ++column)
            hash.mixVec(box.rotation[column]);
        hash.mixVec(box.extents);
        hash.mix(box.colorId);
        hash.mix(packColor(box.color));
    }
    return hash.value;
}

struct NullLogger
{
    void logVec3(const char*, const glm::vec3&) const {}
    void logInt(const char*, int) const {}
};

struct NullRenderer
{
    void drawLine(const glm::vec3&, const glm::vec3&, unsigned int, float) const {}
    void drawCircleArc(const glm::vec3&, const glm::vec3&, float, float, unsigned int, float) const {}
    void drawTriangle(const glm::vec3&, const glm::vec3&, const glm::vec3&, unsigned int) const {}
    void drawMesh(const std::vector<glm::vec3>&, const std::vector<unsigned int>&, unsigned int, unsigned int = 150u) const {}
    void drawSphere(const glm::vec3&, float, unsigned int, float = -1.f) const {}
    void drawPoint(const glm::vec3&) const {}
    void drawSolidBox(const glm::vec3&, const glm::mat3&, const glm::vec3&, unsigned int) const {}
};

struct DrawListQuery
{
    SpatialQueryReport report;
    void setVolumeParentTransform(QueryVolumeId, const glm::mat4&) {}
    SpatialQueryReport overlap(const std::vector<QueryVolumeId>&) const { return report; }
};

struct DrawListReader
{
    glm::mat4 guardTransform{1.f};
    bool isBodyResolvable(BodyId) const { return true; }
    glm::mat4 getBodyTransform(BodyId) const { return guardTransform; }
};

struct DrawListClock
{
    unsigned int predictionTick = 0u;
    float stepDeltaSeconds = kFrameSeconds;
};

struct DrawListSnapshot
{
    DrawListClock clock;
};

struct DrawListRuntime
{
    std::map<unsigned int, simulatableBrawler::AllState> states;
    std::map<unsigned int, std::optional<simulatableBrawler::PlayerInput>> relayed;
    DrawListSnapshot snapshot;

    const simulatableBrawler::AllState* findDisplayVizState(unsigned int id) const
    {
        const auto found = states.find(id);
        return found != states.end() ? &found->second : nullptr;
    }
    const DrawListSnapshot* getDisplaySnapshot() const { return &snapshot; }
    std::optional<simulatableBrawler::PlayerInput> getLastRelayedInput(unsigned int id) const
    {
        const auto found = relayed.find(id);
        return found != relayed.end() ? found->second : std::nullopt;
    }
};

struct DrawListSession
{
    DrawListRuntime runtimeState;
    DrawListQuery query;
    DrawListReader reader;

    bool hasGameThreadVizWorld() const { return true; }
    const DrawListRuntime& runtime() const { return runtimeState; }
    DrawListQuery& editVizQuery() { return query; }
    const DrawListReader& getVizReader() const { return reader; }
};

struct DrawListLocalInput
{
    bool inputComponent = true;
    glm::vec3 aim = simFrame::kForward;
    simulatableBrawler::PlayerInput live = simulatableBrawler::getZeroPlayerInput();

    bool hasInputComponent() const { return inputComponent; }
    glm::vec3 buildAimDirection() const { return aim; }
    simulatableBrawler::PlayerInput buildLatestVisualizationInput() const { return live; }
};

const simulatableBrawler::StaticData& shippedStaticData()
{
    static const simulatableBrawler::StaticData data;
    return data;
}

glm::vec3 aimAtDegrees(float degrees)
{
    const glm::vec3 forward = simFrame::kForward;
    return glm::vec3(glm::rotate(glm::mat4(1.f), glm::radians(degrees), simFrame::kTurnAxis) * glm::vec4(forward, 0.f));
}

struct LocalAim
{
    float angle = 0.f;
    glm::vec3 axis{0.f};
};

LocalAim localAimOn(const glm::vec3& normal, const glm::vec3& aim)
{
    const glm::vec3 heading = glm::normalize(simFrame::flatten(surfaceFrame::tiltFromSurface(normal, aim)));
    const glm::vec3 forward = simFrame::kForward;
    const float aimDot = glm::clamp(glm::dot(heading, forward), -1.f, 1.f);
    LocalAim out;
    out.angle = glm::acos(aimDot);
    out.axis = glm::abs(glm::abs(aimDot) - 1.f) < 0.0001f ? glm::vec3(0.f, -1.f, 0.f) : glm::normalize(glm::cross(forward, heading));
    return out;
}

dAttackGuardSimulation::State guardStateOn(const glm::vec3& normal, const glm::vec3& aim)
{
    const LocalAim local = localAimOn(normal, aim);
    glm::mat4 pose = glm::rotate(glm::mat4(1.f), local.angle, local.axis);
    if (!surfaceFrame::isFlat(normal))
        pose = glm::mat4(surfaceFrame::tiltMatrix(normal)) * pose;
    dAttackGuardSimulation::State guard;
    guard.bodyState.position = kRoot;
    guard.bodyState.rotation = glm::quat_cast(pose);
    return guard;
}

dAttackRadialSimulation::InitialConditions idleIc()
{
    dAttackRadialSimulation::InitialConditions ic{};
    ic.activeAttackSequence = InvalidAttackSequenceId;
    return ic;
}

dAttackRadialSimulation::InitialConditions swingIcOn(const glm::vec3& normal, const glm::vec3& aim)
{
    const LocalAim local = localAimOn(normal, aim);
    dAttackRadialSimulation::InitialConditions ic{};
    ic.activeAttackSequence = 0u;
    const surfaceFrame::AngleAxis frame
        = surfaceFrame::toAngleAxis(surfaceFrame::tiltMatrix(normal) * glm::mat3(glm::rotate(glm::mat4(1.f), local.angle, local.axis)));
    ic.initialAimAngle = frame.angle;
    ic.initialAimRotationAxis = frame.axis;
    return ic;
}

enum class MoveKind
{
    None,
    Left,
    Right,
};

const char* nameOf(MoveKind move)
{
    switch (move)
    {
    case MoveKind::None: return "none";
    case MoveKind::Left: return "left";
    case MoveKind::Right: return "right";
    }
    return "?";
}

glm::vec2 stickFor(MoveKind move)
{
    return move == MoveKind::None ? glm::vec2(0.f) : glm::vec2(1.f, 0.f);
}

glm::vec3 moveWorldFor(MoveKind move, float aimDegrees)
{
    if (move == MoveKind::None)
        return glm::vec3(0.f);
    return aimAtDegrees(aimDegrees + (move == MoveKind::Left ? -70.f : 70.f));
}

simulatableBrawler::PlayerInput inputOf(const glm::vec3& aim, const glm::vec2& stick, const glm::vec3& moveWorld)
{
    simulatableBrawler::PlayerInput input = simulatableBrawler::getZeroPlayerInput();
    input.aimDirection = aim;
    input.moveStick = stick;
    input.moveDirectionWorld = moveWorld;
    return input;
}

struct Scenario
{
    std::string name;
    simulatableBrawler::AllState state;
    SpatialQueryReport report;
    glm::mat4 readerTransform{1.f};
    bool hasInputCollection = true;
    DrawListLocalInput local;
    std::optional<simulatableBrawler::PlayerInput> relayed;
    brawlerPresentation::PresentationOptions options;
    unsigned int predictionTick = 120u;
};

simulatableBrawler::AllState stateOn(const glm::vec3& normal, float aimDegrees, const dAttackRadialSimulation::InitialConditions& ic)
{
    simulatableBrawler::AllState all;
    simulatableBrawler::State& state = all.editState();
    dAttackRadialSimulation::State& radial = state.edit<dAttackRadialSimulation::State>();
    radial.bodyState.position = kRoot;
    radial.currenSequenceId = InvalidAttackSequenceId;
    state.edit<dAttackRadialSimulation::InitialConditions>() = ic;
    state.edit<dAttackGuardSimulation::State>() = guardStateOn(normal, aimAtDegrees(aimDegrees));
    return all;
}

SpatialQueryReport defenderReport(const glm::vec3& position)
{
    SpatialQueryReport report;
    report.hits.push_back({position, BodyId{11u}, BodyId{10u}, CollisionCategories::single(collisionCategory::guard)});
    report.hits.push_back({position, BodyId{12u}, BodyId{10u}, CollisionCategories::single(collisionCategory::body)});
    return report;
}

void addProjectileAndBlock(Scenario& scenario, const glm::vec3& at)
{
    brawlerProjectileSimulation::State& projectiles = scenario.state.editState().edit<brawlerProjectileSimulation::State>();
    projectiles.slots[0].spawnTick = scenario.predictionTick - 10u;
    projectiles.slots[0].bodyState.position = at + simFrame::kUp * 0.5f;
    brawlerProjectileSimulation::DerivedState& derived
        = scenario.state.editDerivedState().edit<brawlerProjectileSimulation::DerivedState>();
    derived.blocks.push_back({at, BodyId{10u}, scenario.predictionTick - 3u});
}

void scenarioGrid(std::vector<Scenario>& out, const char* prefix, const glm::vec3& normal)
{
    constexpr float kAims[] = {0.f, 37.f, 90.f, 200.f, 300.f};
    constexpr MoveKind kMoves[] = {MoveKind::None, MoveKind::Left, MoveKind::Right};
    for (const float aim : kAims)
    {
        const glm::vec3 aimDirection = aimAtDegrees(aim);
        for (const MoveKind move : kMoves)
        {
            const std::string suffix = std::to_string(static_cast<int>(aim)) + "/" + nameOf(move);
            const simulatableBrawler::PlayerInput live = inputOf(aimDirection, stickFor(move), moveWorldFor(move, aim));

            Scenario idle{std::string(prefix) + "aim.idle/" + suffix, stateOn(normal, aim, idleIc())};
            idle.local = DrawListLocalInput{true, aimDirection, live};
            idle.options.movementVisualization = true;
            out.push_back(idle);

            Scenario swing{std::string(prefix) + "aim.swing/" + suffix, stateOn(normal, aim, swingIcOn(normal, aimDirection))};
            swing.local = DrawListLocalInput{true, aimDirection, live};
            swing.state.editState().edit<dAttackMachineSimulation::State>().m_currentState = DAttackState::Attacking;
            swing.state.editDerivedState().edit<dAttackRadialSimulation::DerivedState>().editGuardHits().push_back(
                dAttackRadialSimulation::DAttackHit{kRoot + aimDirection * 1.2f, BodyId{21u}});
            out.push_back(swing);

            Scenario block{std::string(prefix) + "block/" + suffix, stateOn(normal, aim, idleIc())};
            block.local = DrawListLocalInput{true, aimDirection, live};
            const glm::vec3 defender = kRoot + aimDirection * 1.5f;
            block.report = defenderReport(defender);
            block.readerTransform = glm::rotate(glm::mat4(1.f), glm::radians(aim + 185.f), simFrame::kTurnAxis);
            block.readerTransform[3] = glm::vec4(defender, 1.f);
            addProjectileAndBlock(block, defender);
            out.push_back(block);
        }
        const std::string aimName = std::to_string(static_cast<int>(aim));
        for (const DAttackState machineState : {DAttackState::Idle, DAttackState::Attacking})
        {
            Scenario arcs{std::string(prefix) + (machineState == DAttackState::Idle ? "legacyArcs.idle/" : "legacyArcs.attacking/")
                    + aimName,
                stateOn(normal, aim, idleIc())};
            arcs.state.editState().edit<dAttackMachineSimulation::State>().m_currentState = machineState;
            arcs.local = DrawListLocalInput{false, aimDirection, inputOf(aimDirection, glm::vec2(0.f), glm::vec3(0.f))};
            arcs.relayed = inputOf(aimDirection, glm::vec2(0.f, 1.f), aimAtDegrees(aim + 90.f));
            arcs.options.legacyEnemyRangeArcs = true;
            arcs.report.hits.push_back({kRoot + aimAtDegrees(aim + 8.f) * 1.5f, BodyId{21u}, BodyId{20u},
                CollisionCategories::single(collisionCategory::guard)});
            arcs.report.hits.push_back({kRoot + aimAtDegrees(aim + 35.f) * 1.2f + simFrame::kUp * 0.2f, BodyId{23u}, BodyId{22u},
                CollisionCategories::single(collisionCategory::guard)});
            out.push_back(arcs);
        }
    }
}

glm::vec3 aimAtRenderFrame(int frame)
{
    const float t = 0.05f * static_cast<float>(frame + 1);
    return glm::normalize(glm::vec3(t, 0.f, -1.f));
}

void echoStates(std::vector<Scenario>& out)
{
    const glm::vec3 moveWorld(1.f, 0.f, -0.f);
    for (int frame = 0; frame < 4; ++frame)
    {
        Scenario local{"echo.local/frame" + std::to_string(frame), stateOn(simFrame::kUp, 0.f, idleIc())};
        local.local = DrawListLocalInput{true, aimAtRenderFrame(frame), inputOf(aimAtRenderFrame(frame), glm::vec2(0.f, 1.f), moveWorld)};
        local.relayed = inputOf(glm::normalize(glm::vec3(-1.f, 0.f, -0.f)), glm::vec2(0.f, 1.f), moveWorld);
        out.push_back(local);
    }
    Scenario held{"echo.remote/held", stateOn(simFrame::kUp, 0.f, idleIc())};
    held.local.inputComponent = false;
    held.relayed = inputOf(glm::normalize(glm::vec3(-1.f, 0.f, -0.f)), glm::vec2(0.f, 1.f), moveWorld);
    out.push_back(held);
    Scenario none{"echo.remote/none", stateOn(simFrame::kUp, 0.f, idleIc())};
    none.local.inputComponent = false;
    out.push_back(none);
    Scenario detached{"echo.noInputCollection", stateOn(simFrame::kUp, 0.f, idleIc())};
    detached.hasInputCollection = false;
    detached.relayed = inputOf(glm::normalize(glm::vec3(0.f, 0.f, -1.f)), glm::vec2(0.f, 1.f), moveWorld);
    out.push_back(detached);
}

std::vector<Scenario> allScenarios()
{
    std::vector<Scenario> out;
    scenarioGrid(out, "", simFrame::kUp);
    scenarioGrid(out, "slope30/", kThirtyDegreeNormal);
    echoStates(out);
    return out;
}

DrawListSession sessionFor(const Scenario& scenario)
{
    DrawListSession session;
    session.runtimeState.states.emplace(kOwnKey, scenario.state);
    session.runtimeState.relayed.emplace(kOwnKey, scenario.relayed);
    session.runtimeState.snapshot.clock.predictionTick = scenario.predictionTick;
    session.query.report = scenario.report;
    session.reader.guardTransform = scenario.readerTransform;
    return session;
}

brawlerPresentation::BrawlerVizStates freshVizStates()
{
    const std::vector<QueryVolumeId> volumes{QueryVolumeId{3u}};
    brawlerPresentation::BrawlerVizStates states;
    states.target.emplace(volumes);
    states.aim.emplace();
    states.blockPrediction.emplace(volumes);
    return states;
}

template <typename RendererT>
brawlerPresentation::VisualizedFrame runPass(const Scenario& scenario, RendererT renderer, DrawListSession& session,
    brawlerPresentation::BrawlerVizStates& states)
{
    const DrawListLocalInput* local = scenario.hasInputCollection ? &scenario.local : nullptr;
    return brawlerPresentation::visualizeBrawler(session, kOwnKey, local, shippedStaticData(), states, renderer, NullLogger{},
        scenario.options, kFrameSeconds);
}

template <typename RendererT>
brawlerPresentation::VisualizedFrame runPass(const Scenario& scenario, RendererT renderer)
{
    DrawListSession session = sessionFor(scenario);
    brawlerPresentation::BrawlerVizStates states = freshVizStates();
    return runPass(scenario, renderer, session, states);
}

template <typename SessionT, typename LocalInputT, typename RadialRendererT, typename ProjectileRendererT, typename CoreRendererT,
    typename LoggerT>
void preMoveSequence(SessionT& session, unsigned int ownKey, const LocalInputT* m_ownerInputCollection,
    const simulatableBrawler::StaticData& staticData, brawlerPresentation::BrawlerVizStates& states, RadialRendererT radialRenderer,
    ProjectileRendererT projectileRenderer, CoreRendererT coreRenderer, LoggerT loggingFunctor, bool movementVizEnabled,
    bool legacyEnemyRangeArcsEnabled, float DeltaTime)
{
    const simulatableBrawler::AllState* const displayVizState = session.runtime().findDisplayVizState(ownKey);
    if (displayVizState == nullptr)
        return;
    const auto& displayClock = session.runtime().getDisplaySnapshot()->clock;

    {
        const glm::vec3 aimDirection = (m_ownerInputCollection != nullptr) ? m_ownerInputCollection->buildAimDirection() : simFrame::kForward;

        const simulatableBrawler::AllState& attackSimAllState = *displayVizState;
        const simulatableBrawler::State* attackSimState = &(attackSimAllState.getState());

        const std::optional<simulatableBrawler::PlayerInput> relayedInput = session.runtime().getLastRelayedInput(ownKey);
        glm::vec3 tmpAimInput = relayedInput.has_value() ? relayedInput->aimDirection : simFrame::kForward;
        if (m_ownerInputCollection != nullptr && m_ownerInputCollection->hasInputComponent())
            tmpAimInput = aimDirection;

        const bool hasLiveLocalInput = m_ownerInputCollection != nullptr && m_ownerInputCollection->hasInputComponent();
        const std::optional<simulatableBrawler::PlayerInput> vizPlayerInput = simulatableBrawler::selectVisualizationInput(
            hasLiveLocalInput, [m_ownerInputCollection]() { return m_ownerInputCollection->buildLatestVisualizationInput(); },
            relayedInput);

        {
            dAttackRadialVisualization::Input attackCircularVisualizationInput(DeltaTime, tmpAimInput, radialRenderer, loggingFunctor);
            if (dAttackMachineSimulation::isAimRelativeFamily(dAttackMachineSimulation::g_movementScheme.load()))
            {
                dAttackRadialVisualization::visualize2(attackCircularVisualizationInput,
                    (*attackSimState).get<dAttackRadialSimulation::State>(),
                    (*attackSimState).get<dAttackRadialSimulation::InitialConditions>(),
                    attackSimAllState.getDerivedState().get<dAttackRadialSimulation::DerivedState>(),
                    staticData.m_attackSimulationStaticData, states.radial);
            }
            else
            {
                dAttackRadialVisualization::visualize(attackCircularVisualizationInput,
                    (*attackSimState).get<dAttackRadialSimulation::State>(),
                    (*attackSimState).get<dAttackRadialSimulation::InitialConditions>(),
                    attackSimAllState.getDerivedState().get<dAttackRadialSimulation::DerivedState>(),
                    staticData.m_attackSimulationStaticData, states.radial);
            }
        }

        if (vizPlayerInput.has_value())
        {
            dAttackAimVisualization::Input aimInput(DeltaTime, vizPlayerInput->aimDirection, radialRenderer, loggingFunctor,
                vizPlayerInput->moveStick, vizPlayerInput->moveDirectionWorld);
            dAttackAimVisualization::visualizeCircle(aimInput, (*attackSimState).get<dAttackRadialSimulation::State>(),
                (*attackSimState).get<dAttackRadialSimulation::InitialConditions>(),
                attackSimAllState.getDerivedState().get<dAttackRadialSimulation::DerivedState>(),
                staticData.m_attackSimulationStaticData, (*attackSimState).get<dAttackGuardSimulation::State>(), states.aim.value());
        }

        {
            dAttackTargetVisualizationTwo::Input attackTargetVisualizationInput(DeltaTime, tmpAimInput, session.editVizQuery(),
                radialRenderer, legacyEnemyRangeArcsEnabled);
            dAttackTargetVisualizationTwo::visualize(attackTargetVisualizationInput, states.target.value(),
                staticData.m_attackSimulationStaticData, (*attackSimState).get<dAttackMachineSimulation::State>(),
                (*attackSimState).get<dAttackRadialSimulation::State>(), (*attackSimState).get<dAttackGuardSimulation::State>());
        }

        if (vizPlayerInput.has_value())
        {
            dAttackBlockPredictionVisualization::Input blockPredInput(DeltaTime, vizPlayerInput->aimDirection, vizPlayerInput->moveStick,
                vizPlayerInput->moveDirectionWorld, session.getVizReader(), session.editVizQuery(), radialRenderer);
            dAttackBlockPredictionVisualization::visualize(blockPredInput, states.blockPrediction.value(),
                staticData.m_attackSimulationStaticData, (*attackSimState).get<dAttackRadialSimulation::State>(),
                (*attackSimState).get<dAttackGuardSimulation::State>());
        }

        {
            brawlerProjectileVisualization::Input projectileVisualizationInput(projectileRenderer, staticData.m_projectileStaticData,
                displayClock.predictionTick, displayClock.stepDeltaSeconds);
            brawlerProjectileVisualization::visualize(projectileVisualizationInput,
                (*attackSimState).get<brawlerProjectileSimulation::State>(),
                attackSimAllState.getDerivedState().get<brawlerProjectileSimulation::DerivedState>(), states.projectile);
        }

        if (vizPlayerInput.has_value())
        {
            const dAttackRadialSimulation::State& radialState = (*attackSimState).get<dAttackRadialSimulation::State>();
            const glm::mat4 rootTransform = glm::translate(glm::mat4(1.f), radialState.bodyState.position)
                                           * glm::mat4_cast(radialState.bodyState.rotation);
            const DAttackCircle& circle = staticData.m_attackSimulationStaticData.getAttackCircle();
            const aimArrowVisualization::Frame frame{glm::vec3(rootTransform[3]),
                dAttackVisualizationUtils::aimIndicatorUp((*attackSimState).get<dAttackRadialSimulation::InitialConditions>(),
                    (*attackSimState).get<dAttackGuardSimulation::State>()),
                circle.getOuterRadius(), circle.getInnerRadius()};
            aimArrowVisualization::visualize(coreRenderer, vizPlayerInput->aimDirection, vizPlayerInput->moveStick,
                vizPlayerInput->moveDirectionWorld, frame);
        }

        if (movementVizEnabled)
        {
            brawlerMovementVisualization::Input<CoreRendererT> movementVisualizationInput(coreRenderer);
            brawlerMovementVisualization::visualize(movementVisualizationInput, (*attackSimState).get<brawlerMovementSimulation::State>(),
                attackSimAllState.getDerivedState().get<brawlerMovementSimulation::DerivedState>(), staticData.m_movementStaticData);
        }
    }
}

bool sameCall(const Call& a, const Call& b)
{
    return a.op == b.op && a.words == b.words;
}

int firstDifference(const Recording& expected, const Recording& actual)
{
    const std::size_t common = std::min(expected.calls.size(), actual.calls.size());
    for (std::size_t i = 0; i < common; ++i)
    {
        if (!sameCall(expected.calls[i], actual.calls[i]))
            return static_cast<int>(i);
    }
    return expected.calls.size() == actual.calls.size() ? -1 : static_cast<int>(common);
}

std::uint64_t callHash(const Call& call)
{
    FnvHash hash;
    hash.mix(static_cast<std::uint32_t>(call.op));
    hash.mix(static_cast<std::uint32_t>(call.words.size()));
    for (const std::uint32_t word : call.words)
        hash.mix(word);
    return hash.value;
}

template <typename IteratorT>
std::uint64_t sequenceHash(IteratorT first, IteratorT last)
{
    FnvHash hash;
    hash.mix(static_cast<std::uint32_t>(std::distance(first, last)));
    for (IteratorT call = first; call != last; ++call)
    {
        hash.mix(static_cast<std::uint32_t>(call->op));
        hash.mix(static_cast<std::uint32_t>(call->words.size()));
        for (const std::uint32_t word : call->words)
            hash.mix(word);
    }
    return hash.value;
}

std::uint64_t multisetHash(const std::vector<Call>& calls)
{
    std::vector<std::uint64_t> hashes;
    for (const Call& call : calls)
        hashes.push_back(callHash(call));
    std::sort(hashes.begin(), hashes.end());
    FnvHash hash;
    hash.mix(static_cast<std::uint32_t>(hashes.size()));
    for (const std::uint64_t value : hashes)
    {
        hash.mix(static_cast<std::uint32_t>(value));
        hash.mix(static_cast<std::uint32_t>(value >> 32));
    }
    return hash.value;
}

struct GroupRecordings
{
    Recording real;
    Recording radial;
    Recording projectile;
    Recording core;
};

GroupRecordings groupRecordingsOf(const Scenario& scenario)
{
    GroupRecordings recordings;
    runPass(scenario, RecordingRenderer{&recordings.real});
    DrawListSession session = sessionFor(scenario);
    brawlerPresentation::BrawlerVizStates states = freshVizStates();
    preMoveSequence(session, kOwnKey, scenario.hasInputCollection ? &scenario.local : nullptr, shippedStaticData(), states,
        RecordingRenderer{&recordings.radial}, RecordingRenderer{&recordings.projectile}, RecordingRenderer{&recordings.core},
        NullLogger{}, scenario.options.movementVisualization, scenario.options.legacyEnemyRangeArcs, kFrameSeconds);
    return recordings;
}

struct A18ListPin
{
    const char* name;
    std::size_t calls;
    std::size_t coreCalls;
    std::uint64_t coreHash;
    std::uint64_t multiset;
};

constexpr A18ListPin kA18ListPins[] = {
    {"aim.idle/0/none", 100u, 89u, 0xea08a503392c1b52ull, 0xa8f45de96b0d57fdull},
    {"aim.swing/0/none", 14u, 1u, 0xabfb911de3f36651ull, 0xf1006e88a3be2376ull},
    {"block/0/none", 15u, 1u, 0xabfb911de3f36651ull, 0xd469f42a8c9ade8full},
    {"aim.idle/0/left", 106u, 90u, 0x8b2df0c07e8c3473ull, 0xad5232066e620069ull},
    {"aim.swing/0/left", 20u, 2u, 0x8716d1154dabaf74ull, 0xcf57b7f54be42b47ull},
    {"block/0/left", 20u, 2u, 0x8716d1154dabaf74ull, 0x406b2a9afe3e5b75ull},
    {"aim.idle/0/right", 106u, 90u, 0xad48d6fe19ebc17full, 0x9f26d785e0f8482eull},
    {"aim.swing/0/right", 20u, 2u, 0xbf7f731db4ae4578ull, 0x8cb2205aac9c9971ull},
    {"block/0/right", 20u, 2u, 0xbf7f731db4ae4578ull, 0x5e0385ab72d06d7eull},
    {"legacyArcs.idle/0", 28u, 2u, 0x0ee023182029a765ull, 0x15ab5e4a2464ef90ull},
    {"legacyArcs.attacking/0", 26u, 2u, 0x0ee023182029a765ull, 0xe1e65a914ff68987ull},
    {"aim.idle/37/none", 100u, 89u, 0x886c49406d6a0432ull, 0x9a516d13661f4f03ull},
    {"aim.swing/37/none", 14u, 1u, 0x9c332b58bce2c191ull, 0xc7d28d32e55d21f9ull},
    {"block/37/none", 15u, 1u, 0x9c332b58bce2c191ull, 0x198e9f9497129087ull},
    {"aim.idle/37/left", 106u, 90u, 0x5ddfa12e06d7a765ull, 0xbc34cce8d837673bull},
    {"aim.swing/37/left", 20u, 2u, 0x23a056c83e54ee7aull, 0xa7e273aade80211full},
    {"block/37/left", 20u, 2u, 0x23a056c83e54ee7aull, 0x11fce945cb3730d5ull},
    {"aim.idle/37/right", 106u, 90u, 0x6953fa7ca9d46517ull, 0xb8c05d324472175aull},
    {"aim.swing/37/right", 20u, 2u, 0x97ec5ec22ae93660ull, 0x6c20d385792e9a17ull},
    {"block/37/right", 20u, 2u, 0x97ec5ec22ae93660ull, 0x337343c335a525acull},
    {"legacyArcs.idle/37", 28u, 2u, 0x8f88bb343d3ec77aull, 0xbf1c7a9af8d1d76dull},
    {"legacyArcs.attacking/37", 26u, 2u, 0x8f88bb343d3ec77aull, 0x7c9e31f33bd55293ull},
    {"aim.idle/90/none", 100u, 89u, 0x88e466b0ac2fe488ull, 0xb1d06af088bf29e4ull},
    {"aim.swing/90/none", 13u, 1u, 0xcfeb268a16f059cbull, 0x18dd11b9bcbdced4ull},
    {"block/90/none", 15u, 1u, 0xcfeb268a16f059cbull, 0x13fad013231e501cull},
    {"aim.idle/90/left", 106u, 90u, 0x4a6379fddb686cecull, 0x66a3cf70dd620199ull},
    {"aim.swing/90/left", 19u, 2u, 0x48c23f29cbde2257ull, 0x5200388fa6c85dcbull},
    {"block/90/left", 20u, 2u, 0x48c23f29cbde2257ull, 0xb39d43a6b14f6b61ull},
    {"aim.idle/90/right", 106u, 90u, 0xa0a11b7ada822fa1ull, 0x8734389b87835d10ull},
    {"aim.swing/90/right", 19u, 2u, 0x84f9977d250e28beull, 0x5fb94c6544854063ull},
    {"block/90/right", 20u, 2u, 0x84f9977d250e28beull, 0xeca386ec6aa6cd50ull},
    {"legacyArcs.idle/90", 28u, 2u, 0x396e5ee86fbf3983ull, 0xb589cdd753227e41ull},
    {"legacyArcs.attacking/90", 26u, 2u, 0x396e5ee86fbf3983ull, 0xbf87423f44ed7558ull},
    {"aim.idle/200/none", 100u, 89u, 0xea3540e02c5a2c19ull, 0x5d411760cf9a0adaull},
    {"aim.swing/200/none", 13u, 1u, 0xe4f7c5dd02d20126ull, 0x3afa182e706294dbull},
    {"block/200/none", 15u, 1u, 0xe4f7c5dd02d20126ull, 0x1e6e37fc3ccda7ffull},
    {"aim.idle/200/left", 106u, 90u, 0xe0de8b5801f625a1ull, 0x98e485dd77f890ebull},
    {"aim.swing/200/left", 19u, 2u, 0x40e5fdcd62dde3ceull, 0xa3b04026924d3e4cull},
    {"block/200/left", 20u, 2u, 0x40e5fdcd62dde3ceull, 0xb202c174748254efull},
    {"aim.idle/200/right", 106u, 90u, 0x50d85e97135cae95ull, 0x750d15d6ab1f2c94ull},
    {"aim.swing/200/right", 19u, 2u, 0x6d43653c87597cdaull, 0x9e7c284adb4cab78ull},
    {"block/200/right", 20u, 2u, 0x6d43653c87597cdaull, 0xcdab9be760ae1840ull},
    {"legacyArcs.idle/200", 28u, 2u, 0x16987edfc7686615ull, 0x29f133c59dd18162ull},
    {"legacyArcs.attacking/200", 26u, 2u, 0x16987edfc7686615ull, 0x48605a6ceaac2880ull},
    {"aim.idle/300/none", 100u, 89u, 0x4363cb9ce2319708ull, 0xef29d0aa270bcbcbull},
    {"aim.swing/300/none", 14u, 1u, 0x8071dc8ff276998bull, 0x527c92b7ba2aa1c8ull},
    {"block/300/none", 15u, 1u, 0x8071dc8ff276998bull, 0xc155864a1572264cull},
    {"aim.idle/300/left", 106u, 90u, 0x0ebccccbad727f62ull, 0x24350c6cde5c5e52ull},
    {"aim.swing/300/left", 20u, 2u, 0xf2ad8e6ff70fb141ull, 0x1cc70968e227497bull},
    {"block/300/left", 20u, 2u, 0xf2ad8e6ff70fb141ull, 0xcd29cd862ff0e99aull},
    {"aim.idle/300/right", 106u, 90u, 0x0f9b915a7ecdd8f4ull, 0x45dc269882da4874ull},
    {"aim.swing/300/right", 20u, 2u, 0xbffb5ccf45b334ffull, 0xf3e39eba53a5504full},
    {"block/300/right", 20u, 2u, 0xbffb5ccf45b334ffull, 0x6d26f8de46259b9cull},
    {"legacyArcs.idle/300", 28u, 2u, 0x4a8d1167092a5c90ull, 0xb594ad333ab2e494ull},
    {"legacyArcs.attacking/300", 26u, 2u, 0x4a8d1167092a5c90ull, 0xc1c1f0445d51c22aull},
    {"slope30/aim.idle/0/none", 118u, 89u, 0x8a55eb1a6df1aa89ull, 0x273d87a63e1193ccull},
    {"slope30/aim.swing/0/none", 32u, 1u, 0x9e982964bd7fa591ull, 0x2d6f95e0deabaf38ull},
    {"slope30/block/0/none", 33u, 1u, 0xaf0893e1d4952d56ull, 0xa191cbd5c2e1b3e6ull},
    {"slope30/aim.idle/0/left", 133u, 90u, 0x94d162aea888af39ull, 0x59d50d1616f35d1aull},
    {"slope30/aim.swing/0/left", 47u, 2u, 0x252c7ce98e50ed61ull, 0x5055c6e8de39c536ull},
    {"slope30/block/0/left", 47u, 2u, 0x4d659b32a01a2906ull, 0xb011b2b571393852ull},
    {"slope30/aim.idle/0/right", 133u, 90u, 0xce335148685bf45cull, 0x3772b58fd6334602ull},
    {"slope30/aim.swing/0/right", 47u, 2u, 0x0890b7eff018d11cull, 0x1a2ebcac3a53ab86ull},
    {"slope30/block/0/right", 47u, 2u, 0x8645ce00d8f407f7ull, 0x624ffbb718b3911eull},
    {"slope30/legacyArcs.idle/0", 91u, 2u, 0xc8e78189a10223e2ull, 0x183c4a439137378eull},
    {"slope30/legacyArcs.attacking/0", 89u, 2u, 0xc8e78189a10223e2ull, 0x0397b50d0fdfb4b2ull},
    {"slope30/aim.idle/37/none", 118u, 89u, 0x236c9a935c3c64c3ull, 0xe6c0b3edfcc0b9bdull},
    {"slope30/aim.swing/37/none", 32u, 1u, 0x0b125f63d184a954ull, 0x427ff9e7110d2e60ull},
    {"slope30/block/37/none", 33u, 1u, 0x0b125f63d184a954ull, 0xc0817cd31d14b21dull},
    {"slope30/aim.idle/37/left", 133u, 90u, 0x0f5a59e4317f700eull, 0x8defab7c4acbf5b6ull},
    {"slope30/aim.swing/37/left", 47u, 2u, 0xaa06e0607caf6605ull, 0x3343d998af1abc68ull},
    {"slope30/block/37/left", 47u, 2u, 0xaa06e0607caf6605ull, 0xad6bb0f851474e1cull},
    {"slope30/aim.idle/37/right", 133u, 90u, 0x75bfa6cdf91b437aull, 0x78cec8c9abbb5ddeull},
    {"slope30/aim.swing/37/right", 47u, 2u, 0x992334ebbe766369ull, 0xb43e8cca2edfbd0dull},
    {"slope30/block/37/right", 47u, 2u, 0x992334ebbe766369ull, 0xa7f4e3a1ed4f840cull},
    {"slope30/legacyArcs.idle/37", 91u, 2u, 0x744c1183e7161009ull, 0xceb27ff3f99589dfull},
    {"slope30/legacyArcs.attacking/37", 89u, 2u, 0x744c1183e7161009ull, 0xffc963752b9919deull},
    {"slope30/aim.idle/90/none", 118u, 89u, 0x6d2f1a78bc12fb1full, 0xeb5a1864f69c8143ull},
    {"slope30/aim.swing/90/none", 31u, 1u, 0xe2b3e7a7c3d9d682ull, 0x32b30f1e346a20deull},
    {"slope30/block/90/none", 33u, 1u, 0x4a3852e31ada6888ull, 0x60dc7f1e2fcd5fd2ull},
    {"slope30/aim.idle/90/left", 133u, 90u, 0xa93efb2eabe07683ull, 0xc91a7ef86a91e260ull},
    {"slope30/aim.swing/90/left", 46u, 2u, 0x7d7da087cb0cfc68ull, 0x921924dd13fb4106ull},
    {"slope30/block/90/left", 47u, 2u, 0xc203fff6c0a1b044ull, 0x0bb2378ca0a97ebcull},
    {"slope30/aim.idle/90/right", 133u, 90u, 0xcbc590ee96b76576ull, 0xea4e27cf8317946aull},
    {"slope30/aim.swing/90/right", 46u, 2u, 0x70835ceee0c0f665ull, 0x3dd8d82afca099a4ull},
    {"slope30/block/90/right", 47u, 2u, 0x1b124379e06317adull, 0xe045af0451059622ull},
    {"slope30/legacyArcs.idle/90", 91u, 2u, 0xa4e6768586937c7eull, 0x54d0d008d049c11eull},
    {"slope30/legacyArcs.attacking/90", 89u, 2u, 0xa4e6768586937c7eull, 0xe9f4b2851f66ef1cull},
    {"slope30/aim.idle/200/none", 118u, 89u, 0x503a4f241b929bbcull, 0x4146f52ad4d9c66aull},
    {"slope30/aim.swing/200/none", 31u, 1u, 0x23bfa1ac8bf4f001ull, 0xbf6a9758836f69a5ull},
    {"slope30/block/200/none", 33u, 1u, 0x8dc963caa3458827ull, 0x37765be4d0b3782cull},
    {"slope30/aim.idle/200/left", 133u, 90u, 0xdfc69c4117b7c3abull, 0xcd3438954e2d41a5ull},
    {"slope30/aim.swing/200/left", 46u, 2u, 0x3ad063c907ddcb95ull, 0xb84bf9380b251e06ull},
    {"slope30/block/200/left", 47u, 2u, 0x4acf47958c10f6bcull, 0x11a1863a9a954595ull},
    {"slope30/aim.idle/200/right", 133u, 90u, 0xc8abed0a45c146b8ull, 0xe86029ea2c1e67f3ull},
    {"slope30/aim.swing/200/right", 46u, 2u, 0x391b0e8fb14b4c6aull, 0x319be09831fb8c36ull},
    {"slope30/block/200/right", 47u, 2u, 0x33fe375347370dcbull, 0x95596df5bf48a593ull},
    {"slope30/legacyArcs.idle/200", 91u, 2u, 0x059ecbc53031acabull, 0xd64fbc97bfbbfbe0ull},
    {"slope30/legacyArcs.attacking/200", 89u, 2u, 0x059ecbc53031acabull, 0x9a2cf950b5d29cebull},
    {"slope30/aim.idle/300/none", 118u, 89u, 0x460010b31db5bb86ull, 0xf338c8197aecb084ull},
    {"slope30/aim.swing/300/none", 32u, 1u, 0x6104c4f45d47178dull, 0x7f25c7108c16713cull},
    {"slope30/block/300/none", 33u, 1u, 0x6104c4f45d47178dull, 0xb20c7170b6309bd6ull},
    {"slope30/aim.idle/300/left", 133u, 90u, 0x6897bda600a6c118ull, 0x0205871dd450d8efull},
    {"slope30/aim.swing/300/left", 47u, 2u, 0xd137a3b39a77f04bull, 0x98ab61c210ffc9f1ull},
    {"slope30/block/300/left", 47u, 2u, 0xd137a3b39a77f04bull, 0xaeef718c573c05dbull},
    {"slope30/aim.idle/300/right", 133u, 90u, 0x950ff3b1fd7e27acull, 0xc8b2f3f6f8070dd2ull},
    {"slope30/aim.swing/300/right", 47u, 2u, 0xb80a087153fd4847ull, 0x3526ab0bbd8f325cull},
    {"slope30/block/300/right", 47u, 2u, 0xb80a087153fd4847ull, 0xe8451c477ce049daull},
    {"slope30/legacyArcs.idle/300", 91u, 2u, 0x012ec6bf1c893aeeull, 0xdbd01fad9c6de443ull},
    {"slope30/legacyArcs.attacking/300", 89u, 2u, 0x012ec6bf1c893aeeull, 0x4b713a79852a6e88ull},
    {"echo.local/frame0", 18u, 2u, 0xd455b1d8a0b229d3ull, 0x934fc35a686f228eull},
    {"echo.local/frame1", 18u, 2u, 0x661c5b74502635e0ull, 0xaeb73ef9a861d503ull},
    {"echo.local/frame2", 18u, 2u, 0x18807f28b46f220eull, 0x866588402c7b1c17ull},
    {"echo.local/frame3", 18u, 2u, 0x47c59a6e74074965ull, 0x700b1757e193aa07ull},
    {"echo.remote/held", 13u, 2u, 0x2ba582b66a4d07c0ull, 0x68a8c72896b6aaa2ull},
    {"echo.remote/none", 0u, 0u, 0x4d25767f9dce13f5ull, 0x4d25767f9dce13f5ull},
    {"echo.noInputCollection", 18u, 2u, 0xf4d4984e96179989ull, 0xad4c106e42efe0b4ull},
};

struct RecordedListHash
{
    const char* name;
    std::size_t commands;
    std::uint64_t hash;
};

constexpr RecordedListHash kRecordedListHashes[] = {
    {"aim.idle/0/none", 100u, 0x0f8f57dc742ce1a8ull},
    {"aim.swing/0/none", 14u, 0xf9aa4d9dbf4881d1ull},
    {"block/0/none", 15u, 0xbeafe2e27d94aa15ull},
    {"aim.idle/0/left", 106u, 0xbf4ad257d36312d0ull},
    {"aim.swing/0/left", 20u, 0xf58a8d17c791a332ull},
    {"block/0/left", 20u, 0xae8419e04cec0ea6ull},
    {"aim.idle/0/right", 106u, 0xc9951bde3b6799dcull},
    {"aim.swing/0/right", 20u, 0x94c1be5569cc9436ull},
    {"block/0/right", 20u, 0xa22e2cbfbe36ffeeull},
    {"legacyArcs.idle/0", 28u, 0xc46cf1c6728f32b3ull},
    {"legacyArcs.attacking/0", 26u, 0xb1b677e75e010b56ull},
    {"aim.idle/37/none", 100u, 0xef6998e00155690bull},
    {"aim.swing/37/none", 14u, 0x76b4406f39349184ull},
    {"block/37/none", 15u, 0xe328a9de801f664aull},
    {"aim.idle/37/left", 106u, 0x342ee09d3c178f87ull},
    {"aim.swing/37/left", 20u, 0xe90f2479b5ab88e6ull},
    {"block/37/left", 20u, 0xfd3bacc489e153f1ull},
    {"aim.idle/37/right", 106u, 0xb8d579961a7df63aull},
    {"aim.swing/37/right", 20u, 0x21459d0e29f9f7bcull},
    {"block/37/right", 20u, 0xa6331d37fdc0def0ull},
    {"legacyArcs.idle/37", 28u, 0x747a8a0a0dd2b232ull},
    {"legacyArcs.attacking/37", 26u, 0xc7a319dc9aaabda7ull},
    {"aim.idle/90/none", 100u, 0x44ad61b42ecb7a2cull},
    {"aim.swing/90/none", 13u, 0xeb858e9003a488eeull},
    {"block/90/none", 15u, 0xb5ec52f52fab88faull},
    {"aim.idle/90/left", 106u, 0x83336bfadf29f94full},
    {"aim.swing/90/left", 19u, 0xde81ad1a7677c395ull},
    {"block/90/left", 20u, 0x782bf133933a7729ull},
    {"aim.idle/90/right", 106u, 0x84167c16aafb0b26ull},
    {"aim.swing/90/right", 19u, 0x11d4e3caebdb713full},
    {"block/90/right", 20u, 0xf9c7551f337e75e4ull},
    {"legacyArcs.idle/90", 28u, 0x454ad2e4b1f1d19full},
    {"legacyArcs.attacking/90", 26u, 0x48130c5bc5558dd8ull},
    {"aim.idle/200/none", 100u, 0xe67bbbefd2202245ull},
    {"aim.swing/200/none", 13u, 0x88d442a29312cc4full},
    {"block/200/none", 15u, 0x017387756114d843ull},
    {"aim.idle/200/left", 106u, 0xbb302de9bff2a451ull},
    {"aim.swing/200/left", 19u, 0x9278f98872fa038bull},
    {"block/200/left", 20u, 0x38384dad0ca58237ull},
    {"aim.idle/200/right", 106u, 0xf1750099bf132e58ull},
    {"aim.swing/200/right", 19u, 0x00d70fc04f8e83d1ull},
    {"block/200/right", 20u, 0xae3cca4cd05b6ab6ull},
    {"legacyArcs.idle/200", 28u, 0x778598065bcc90caull},
    {"legacyArcs.attacking/200", 26u, 0x00cfa0ed36bd68aaull},
    {"aim.idle/300/none", 100u, 0x411d0438ddaf5e06ull},
    {"aim.swing/300/none", 14u, 0x4254f6603ad02776ull},
    {"block/300/none", 15u, 0x9c2d0c7719251f06ull},
    {"aim.idle/300/left", 106u, 0x3d3e186b2e3bdd97ull},
    {"aim.swing/300/left", 20u, 0x0066e6556f844289ull},
    {"block/300/left", 20u, 0x7f9513894a5a2afdull},
    {"aim.idle/300/right", 106u, 0xc8ec5688765a67bfull},
    {"aim.swing/300/right", 20u, 0x869692c2b0db2e6full},
    {"block/300/right", 20u, 0x2a1c8ba9f8ff2699ull},
    {"legacyArcs.idle/300", 28u, 0x6d171b77a5b71315ull},
    {"legacyArcs.attacking/300", 26u, 0xb18d9fa4cb205736ull},
    {"slope30/aim.idle/0/none", 118u, 0x5557b02c37868d66ull},
    {"slope30/aim.swing/0/none", 32u, 0x8b6588182eba05a1ull},
    {"slope30/block/0/none", 33u, 0x7d1e90498cd1fd91ull},
    {"slope30/aim.idle/0/left", 133u, 0x5c82b67ea0a414f0ull},
    {"slope30/aim.swing/0/left", 47u, 0x5a9e0b9023bce61aull},
    {"slope30/block/0/left", 47u, 0xaf8fce3f06634c9aull},
    {"slope30/aim.idle/0/right", 133u, 0xff02192a19c08194ull},
    {"slope30/aim.swing/0/right", 47u, 0x841ca4890d182038ull},
    {"slope30/block/0/right", 47u, 0xbc7688ec94bf3f6aull},
    {"slope30/legacyArcs.idle/0", 91u, 0xffe5468268ec4dd7ull},
    {"slope30/legacyArcs.attacking/0", 89u, 0x302d81c76b41d77bull},
    {"slope30/aim.idle/37/none", 118u, 0x8048dd246fe7d3e0ull},
    {"slope30/aim.swing/37/none", 32u, 0xa2691f27ac1441fdull},
    {"slope30/block/37/none", 33u, 0x27e4460584d1f41bull},
    {"slope30/aim.idle/37/left", 133u, 0x7f07e1b287e9c6c5ull},
    {"slope30/aim.swing/37/left", 47u, 0xaea3131e826d4c99ull},
    {"slope30/block/37/left", 47u, 0x507cc29868a4a3a7ull},
    {"slope30/aim.idle/37/right", 133u, 0xe6077a65e44b0d4eull},
    {"slope30/aim.swing/37/right", 47u, 0xeaf88db852f4e84full},
    {"slope30/block/37/right", 47u, 0xe85f518e30705d4cull},
    {"slope30/legacyArcs.idle/37", 91u, 0x904301e52e595a23ull},
    {"slope30/legacyArcs.attacking/37", 89u, 0x27426a5a248b345dull},
    {"slope30/aim.idle/90/none", 118u, 0x9faa83c079580f4eull},
    {"slope30/aim.swing/90/none", 31u, 0x01b048ee375033fbull},
    {"slope30/block/90/none", 33u, 0x91be67ce446e215aull},
    {"slope30/aim.idle/90/left", 133u, 0xafac5bb4973299dcull},
    {"slope30/aim.swing/90/left", 46u, 0x98118042f8048d44ull},
    {"slope30/block/90/left", 47u, 0xdf318d2ef690ebaeull},
    {"slope30/aim.idle/90/right", 133u, 0x8333c7269c4e116full},
    {"slope30/aim.swing/90/right", 46u, 0xbb8f48af4a173925ull},
    {"slope30/block/90/right", 47u, 0xa132e782f10ba345ull},
    {"slope30/legacyArcs.idle/90", 91u, 0xf8cf6fbf168c4c9aull},
    {"slope30/legacyArcs.attacking/90", 89u, 0x9d49ccd8bceaf95bull},
    {"slope30/aim.idle/200/none", 118u, 0xe2b5a67134e4beb2ull},
    {"slope30/aim.swing/200/none", 31u, 0xf274d8c04867349dull},
    {"slope30/block/200/none", 33u, 0x6cdd8bcf98439a41ull},
    {"slope30/aim.idle/200/left", 133u, 0x72f753bde18213fbull},
    {"slope30/aim.swing/200/left", 46u, 0x02709669ba2f24c5ull},
    {"slope30/block/200/left", 47u, 0xb863cdade4d8dd8dull},
    {"slope30/aim.idle/200/right", 133u, 0xf42809e6df316573ull},
    {"slope30/aim.swing/200/right", 46u, 0xd4e519234107ea8bull},
    {"slope30/block/200/right", 47u, 0x9d2ebb95bd50fee1ull},
    {"slope30/legacyArcs.idle/200", 91u, 0x0a7c38e6ab4e9eadull},
    {"slope30/legacyArcs.attacking/200", 89u, 0x6923aa59b8d156f0ull},
    {"slope30/aim.idle/300/none", 118u, 0xfb63fdf2c1754df5ull},
    {"slope30/aim.swing/300/none", 32u, 0x4945d08b1bb47556ull},
    {"slope30/block/300/none", 33u, 0x91f75d0791af254eull},
    {"slope30/aim.idle/300/left", 133u, 0x07bea69fe5636deeull},
    {"slope30/aim.swing/300/left", 47u, 0xe7cca73c4e3d3280ull},
    {"slope30/block/300/left", 47u, 0xd58c708b50f58c14ull},
    {"slope30/aim.idle/300/right", 133u, 0x2b9d5264bf078f33ull},
    {"slope30/aim.swing/300/right", 47u, 0x375cefab599b4697ull},
    {"slope30/block/300/right", 47u, 0xf72613239297cf19ull},
    {"slope30/legacyArcs.idle/300", 91u, 0xf4c2fb8780b10b6full},
    {"slope30/legacyArcs.attacking/300", 89u, 0x73a9a566740eba81ull},
    {"echo.local/frame0", 18u, 0xb47ba1daed0a6938ull},
    {"echo.local/frame1", 18u, 0x9fcff0788e046c68ull},
    {"echo.local/frame2", 18u, 0x2f825be881cd0351ull},
    {"echo.local/frame3", 18u, 0x047cafe02a895d30ull},
    {"echo.remote/held", 13u, 0x866801760c5a6266ull},
    {"echo.remote/none", 0u, 0x943cf28841434e75ull},
    {"echo.noInputCollection", 18u, 0x1f39af21c250f396ull},
};

vizDrawList::VizDrawListCapacity maxOf(const vizDrawList::VizDrawListCapacity& a, const vizDrawList::VizDrawListCapacity& b)
{
    return vizDrawList::VizDrawListCapacity{std::max(a.commands, b.commands), std::max(a.vertices, b.vertices),
        std::max(a.indices, b.indices), std::max(a.lines, b.lines), std::max(a.arcs, b.arcs), std::max(a.batches, b.batches),
        std::max(a.spheres, b.spheres), std::max(a.points, b.points), std::max(a.boxes, b.boxes)};
}

bool fits(const vizDrawList::VizDrawListCapacity& used, const vizDrawList::VizDrawListCapacity& capacity)
{
    return used.commands <= capacity.commands && used.vertices <= capacity.vertices && used.indices <= capacity.indices
        && used.lines <= capacity.lines && used.arcs <= capacity.arcs && used.batches <= capacity.batches
        && used.spheres <= capacity.spheres && used.points <= capacity.points && used.boxes <= capacity.boxes;
}

void printCapacity(const char* label, const vizDrawList::VizDrawListCapacity& c)
{
    std::printf("[PresentationDrawList.capacity] %s commands=%u vertices=%u indices=%u lines=%u arcs=%u batches=%u spheres=%u "
                "points=%u boxes=%u\n",
        label, c.commands, c.vertices, c.indices, c.lines, c.arcs, c.batches, c.spheres, c.points, c.boxes);
}

struct DrawListAllocations
{
    static inline std::uint64_t count = 0u;
};

template <typename T>
struct DrawListCountingAllocator
{
    using value_type = T;

    DrawListCountingAllocator() = default;
    template <typename U>
    DrawListCountingAllocator(const DrawListCountingAllocator<U>&) noexcept
    {}

    T* allocate(std::size_t n)
    {
        ++DrawListAllocations::count;
        return std::allocator<T>{}.allocate(n);
    }
    void deallocate(T* pointer, std::size_t n) noexcept { std::allocator<T>{}.deallocate(pointer, n); }

    template <typename U>
    bool operator==(const DrawListCountingAllocator<U>&) const noexcept
    {
        return true;
    }
};

using CountingDrawList = vizDrawList::BasicVizDrawList<DrawListCountingAllocator<std::byte>>;
using CountingDrawListRenderer = vizDrawList::BasicDrawListRenderer<DrawListCountingAllocator<std::byte>>;
using CountingTimedPrimitives = vizDrawList::BasicTimedPrimitives<DrawListCountingAllocator<std::byte>>;

#if OG_PRESENTATION_DRAW_LIST_TEST_COUNTS_ENGINE_ALLOCATIONS
class ThreadAllocationCounter final : public FMalloc
{
public:
    explicit ThreadAllocationCounter(FMalloc* inner)
        : m_inner(inner)
        , m_thread(std::this_thread::get_id())
    {}

    std::uint64_t allocations() const { return m_allocations.load(std::memory_order_relaxed); }

    void* Malloc(SIZE_T count, uint32 alignment) override
    {
        note();
        return m_inner->Malloc(count, alignment);
    }
    void* TryMalloc(SIZE_T count, uint32 alignment) override
    {
        note();
        return m_inner->TryMalloc(count, alignment);
    }
    void* Realloc(void* original, SIZE_T count, uint32 alignment) override
    {
        note();
        return m_inner->Realloc(original, count, alignment);
    }
    void* TryRealloc(void* original, SIZE_T count, uint32 alignment) override
    {
        note();
        return m_inner->TryRealloc(original, count, alignment);
    }
    void Free(void* original) override { m_inner->Free(original); }
    void* MallocZeroed(SIZE_T count, uint32 alignment) override
    {
        note();
        return m_inner->MallocZeroed(count, alignment);
    }
    void* TryMallocZeroed(SIZE_T count, uint32 alignment) override
    {
        note();
        return m_inner->TryMallocZeroed(count, alignment);
    }
    SIZE_T QuantizeSize(SIZE_T count, uint32 alignment) override { return m_inner->QuantizeSize(count, alignment); }
    bool GetAllocationSize(void* original, SIZE_T& sizeOut) override { return m_inner->GetAllocationSize(original, sizeOut); }
    void Trim(bool trimThreadCaches) override { m_inner->Trim(trimThreadCaches); }
    void SetupTLSCachesOnCurrentThread() override { m_inner->SetupTLSCachesOnCurrentThread(); }
    void MarkTLSCachesAsUsedOnCurrentThread() override { m_inner->MarkTLSCachesAsUsedOnCurrentThread(); }
    void MarkTLSCachesAsUnusedOnCurrentThread() override { m_inner->MarkTLSCachesAsUnusedOnCurrentThread(); }
    void ClearAndDisableTLSCachesOnCurrentThread() override { m_inner->ClearAndDisableTLSCachesOnCurrentThread(); }
    bool IsInternallyThreadSafe() const override { return m_inner->IsInternallyThreadSafe(); }
    bool ValidateHeap() override { return m_inner->ValidateHeap(); }
    const TCHAR* GetDescriptiveName() override { return m_inner->GetDescriptiveName(); }

private:
    void note()
    {
        if (std::this_thread::get_id() == m_thread)
            m_allocations.fetch_add(1u, std::memory_order_relaxed);
    }

    FMalloc* m_inner;
    std::thread::id m_thread;
    std::atomic<std::uint64_t> m_allocations{0u};
};

class EngineAllocationScope
{
public:
    EngineAllocationScope()
        : m_previous(UE::Private::GMalloc)
        , m_counter(m_previous)
    {
        UE::Private::GMalloc = &m_counter;
    }
    ~EngineAllocationScope() { UE::Private::GMalloc = m_previous; }

    EngineAllocationScope(const EngineAllocationScope&) = delete;
    EngineAllocationScope& operator=(const EngineAllocationScope&) = delete;

    std::uint64_t allocations() const { return m_counter.allocations(); }

private:
    FMalloc* m_previous;
    ThreadAllocationCounter m_counter;
};
#endif

simulatableBrawler::AllState swingFrameState(int frame)
{
    const glm::vec3 aim = aimAtDegrees(20.f + 0.5f * static_cast<float>(frame));
    const bool swinging = frame >= 10 && frame < 70;
    simulatableBrawler::AllState all = stateOn(simFrame::kUp, 20.f + 0.5f * static_cast<float>(frame),
        swinging ? swingIcOn(simFrame::kUp, aimAtDegrees(20.f)) : idleIc());
    simulatableBrawler::State& state = all.editState();
    state.edit<dAttackRadialSimulation::State>().bodyState.rotation
        = glm::angleAxis(-1.2f + 0.04f * static_cast<float>(frame - 10), simFrame::kTurnAxis);
    state.edit<dAttackMachineSimulation::State>().m_currentState = swinging ? DAttackState::Attacking : DAttackState::Idle;
    if (frame >= 30 && frame < 33)
    {
        all.editDerivedState().edit<dAttackRadialSimulation::DerivedState>().editGuardHits().push_back(
            dAttackRadialSimulation::DAttackHit{kRoot + aim * 1.2f, BodyId{21u}});
    }
    if (frame >= 40 && frame < 80)
    {
        brawlerProjectileSimulation::ProjectileSlot& slot = state.edit<brawlerProjectileSimulation::State>().slots[0];
        slot.spawnTick = 100u;
        slot.bodyState.position = kRoot + aim * (0.1f * static_cast<float>(frame - 40));
    }
    if (frame >= 60 && frame < 63)
    {
        all.editDerivedState().edit<brawlerProjectileSimulation::DerivedState>().blocks.push_back(
            {kRoot + aim * 1.5f, BodyId{10u}, static_cast<std::uint32_t>(100 + frame)});
    }
    return all;
}

Scenario swingScenario(int frame, unsigned int key)
{
    const glm::vec3 aim = aimAtDegrees(20.f + 0.5f * static_cast<float>(frame) + 40.f * static_cast<float>(key));
    Scenario scenario{"swing/" + std::to_string(frame), swingFrameState(frame)};
    scenario.local = DrawListLocalInput{true, aim, inputOf(aim, glm::vec2(0.f, 1.f), aimAtDegrees(70.f))};
    scenario.options.movementVisualization = true;
    scenario.predictionTick = 100u + static_cast<unsigned int>(frame);
    const glm::vec3 defender = kRoot + aim * 1.5f;
    scenario.report = defenderReport(defender);
    scenario.readerTransform = glm::rotate(glm::mat4(1.f), glm::radians(185.f), simFrame::kTurnAxis);
    scenario.readerTransform[3] = glm::vec4(defender, 1.f);
    return scenario;
}

struct Crowd
{
    DrawListSession session;
    std::vector<DrawListLocalInput> locals;
    std::vector<brawlerPresentation::BrawlerVizStates> states;
    brawlerPresentation::PresentationOptions options;
};

constexpr unsigned int kCrowdSize = 8u;

void setCrowdFrame(Crowd& crowd, int frame)
{
    crowd.session.runtimeState.states.clear();
    crowd.session.runtimeState.relayed.clear();
    crowd.locals.resize(kCrowdSize);
    if (crowd.states.size() != kCrowdSize)
    {
        crowd.states.clear();
        for (unsigned int key = 1u; key <= kCrowdSize; ++key)
            crowd.states.push_back(freshVizStates());
    }
    for (unsigned int key = 1u; key <= kCrowdSize; ++key)
    {
        const Scenario scenario = swingScenario(frame + static_cast<int>(key) * 7, key);
        crowd.session.runtimeState.states.emplace(key, scenario.state);
        crowd.session.runtimeState.relayed.emplace(key, scenario.relayed);
        crowd.session.runtimeState.snapshot.clock.predictionTick = scenario.predictionTick;
        crowd.session.query.report = scenario.report;
        crowd.session.reader.guardTransform = scenario.readerTransform;
        crowd.locals[key - 1u] = scenario.local;
        crowd.options = scenario.options;
    }
}

template <typename RendererFactoryT>
void drawCrowd(Crowd& crowd, RendererFactoryT&& rendererFor)
{
    for (unsigned int key = 1u; key <= kCrowdSize; ++key)
    {
        brawlerPresentation::visualizeBrawler(crowd.session, key, &crowd.locals[key - 1u], shippedStaticData(), crowd.states[key - 1u],
            rendererFor(key), NullLogger{}, crowd.options, kFrameSeconds);
    }
}

} // namespace presentationDrawListTest

namespace presentationDrawListGroups
{

std::vector<ScenarioGroups> groupsOfEveryScenario()
{
    using namespace presentationDrawListTest;
    std::vector<ScenarioGroups> out;
    for (const Scenario& scenario : allScenarios())
    {
        const GroupRecordings recordings = groupRecordingsOf(scenario);
        Recording concatenation = recordings.radial;
        concatenation.calls.insert(concatenation.calls.end(), recordings.projectile.calls.begin(), recordings.projectile.calls.end());
        concatenation.calls.insert(concatenation.calls.end(), recordings.core.calls.begin(), recordings.core.calls.end());

        const std::vector<Call>& real = recordings.real.calls;
        const std::size_t radialEnd = std::min(recordings.radial.calls.size(), real.size());
        const std::size_t projectileEnd = std::min(radialEnd + recordings.projectile.calls.size(), real.size());

        ScenarioGroups groups;
        groups.name = scenario.name;
        groups.calls = real.size();
        groups.radial = GroupHash{radialEnd, sequenceHash(real.begin(), real.begin() + radialEnd)};
        groups.projectile = GroupHash{projectileEnd - radialEnd,
            sequenceHash(real.begin() + radialEnd, real.begin() + projectileEnd)};
        groups.core = GroupHash{real.size() - projectileEnd, sequenceHash(real.begin() + projectileEnd, real.end())};
        groups.multiset = multisetHash(real);
        groups.concatenationHolds = firstDifference(concatenation, recordings.real) == -1;
        out.push_back(groups);
    }
    return out;
}

} // namespace presentationDrawListGroups

TEST_CASE("PresentationDrawList.TheDrawListDecodesToTheSeamCallsBitForBit", "[CharacterViz][PresentationDrawList]")
{
    using namespace presentationDrawListTest;
    const std::vector<Scenario> scenarios = allScenarios();
    REQUIRE(scenarios.size() == 117u);
    int matched = 0;
    std::size_t calls = 0u;
    std::size_t arcs = 0u;
    std::size_t meshes = 0u;
    std::size_t spheres = 0u;
    for (const Scenario& scenario : scenarios)
    {
        INFO(scenario.name);
        Recording recorded;
        runPass(scenario, RecordingRenderer{&recorded});
        vizDrawList::VizDrawList list;
        runPass(scenario, vizDrawList::DrawListRenderer(list, kOwnKey));
        CHECK(list.overflowCount() == 0u);
        const Recording decoded = decode(list);
        const int difference = firstDifference(recorded, decoded);
        CHECK(difference == -1);
        matched += difference == -1 ? 1 : 0;
        calls += recorded.calls.size();
        for (const Call& call : recorded.calls)
        {
            arcs += call.op == VizOp::CircleArc ? 1u : 0u;
            meshes += call.op == VizOp::Mesh || call.op == VizOp::Triangle ? 1u : 0u;
            spheres += call.op == VizOp::Sphere ? 1u : 0u;
        }
    }
    std::printf("[PresentationDrawList.transcription] scenarios=%zu matched=%d calls=%zu arcs=%zu meshesAndTriangles=%zu spheres=%zu\n",
        scenarios.size(), matched, calls, arcs, meshes, spheres);
    CHECK(matched == static_cast<int>(scenarios.size()));
    CHECK(arcs > 0u);
    CHECK(meshes > 0u);
    CHECK(spheres > 0u);
}

TEST_CASE("PresentationDrawList.VisualizeBrawlerMakesThePreMoveCallSequence", "[CharacterViz][PresentationDrawList]")
{
    using namespace presentationDrawListTest;
    int matched = 0;
    const std::vector<Scenario> scenarios = allScenarios();
    for (const Scenario& scenario : scenarios)
    {
        INFO(scenario.name);
        Recording moved;
        runPass(scenario, RecordingRenderer{&moved});
        Recording before;
        DrawListSession session = sessionFor(scenario);
        brawlerPresentation::BrawlerVizStates states = freshVizStates();
        preMoveSequence(session, kOwnKey, scenario.hasInputCollection ? &scenario.local : nullptr, shippedStaticData(), states,
            RecordingRenderer{&before}, RecordingRenderer{&before}, RecordingRenderer{&before}, NullLogger{},
            scenario.options.movementVisualization, scenario.options.legacyEnemyRangeArcs, kFrameSeconds);
        const int difference = firstDifference(before, moved);
        CHECK(difference == -1);
        matched += difference == -1 ? 1 : 0;
    }
    CHECK(matched == static_cast<int>(scenarios.size()));
}

TEST_CASE("PresentationDrawList.ReplayDrawsTheRecordedCalls", "[CharacterViz][PresentationDrawList]")
{
    using namespace presentationDrawListTest;
    int matched = 0;
    const std::vector<Scenario> scenarios = allScenarios();
    for (const Scenario& scenario : scenarios)
    {
        INFO(scenario.name);
        Recording recorded;
        runPass(scenario, RecordingRenderer{&recorded});
        vizDrawList::VizDrawList list;
        runPass(scenario, vizDrawList::DrawListRenderer(list, kOwnKey));
        Recording replayed;
        vizDrawList::replay(list, RecordingRenderer{&replayed});
        const int difference = firstDifference(recorded, replayed);
        CHECK(difference == -1);
        matched += difference == -1 ? 1 : 0;
    }
    CHECK(matched == static_cast<int>(scenarios.size()));
}

TEST_CASE("PresentationDrawList.TheDrawListHashesAreTheRecordedOnes", "[CharacterViz][PresentationDrawList]")
{
    using namespace presentationDrawListTest;
    const std::vector<Scenario> scenarios = allScenarios();
    int matched = 0;
    for (const Scenario& scenario : scenarios)
    {
        vizDrawList::VizDrawList list;
        runPass(scenario, vizDrawList::DrawListRenderer(list, kOwnKey));
        const std::uint64_t hash = hashOfList(list);
        std::printf("    {\"%s\", %zuu, 0x%016llxull},\n", scenario.name.c_str(), list.commands().size(),
            static_cast<unsigned long long>(hash));
        for (const RecordedListHash& recorded : kRecordedListHashes)
        {
            if (scenario.name == recorded.name)
            {
                INFO(scenario.name);
                CHECK(list.commands().size() == recorded.commands);
                CHECK(hash == recorded.hash);
                ++matched;
            }
        }
    }
    CHECK(std::size(kRecordedListHashes) == scenarios.size());
    CHECK(matched == static_cast<int>(scenarios.size()));
}

TEST_CASE("PresentationDrawList.TheCoreGroupIsA18sCoreCalls", "[CharacterViz][PresentationDrawList]")
{
    using namespace presentationDrawListTest;
    using namespace presentationDrawListGroups;
    const std::vector<ScenarioGroups> scenarios = groupsOfEveryScenario();
    REQUIRE(scenarios.size() == std::size(kA18ListPins));
    int matched = 0;
    for (const ScenarioGroups& groups : scenarios)
    {
        INFO(groups.name);
        const A18ListPin* pin = nullptr;
        for (const A18ListPin& row : kA18ListPins)
            pin = groups.name == row.name ? &row : pin;
        REQUIRE(pin != nullptr);
        CHECK(groups.concatenationHolds);
        CHECK(groups.core.calls == pin->coreCalls);
        CHECK(groups.core.hash == pin->coreHash);
        matched += groups.core.calls == pin->coreCalls && groups.core.hash == pin->coreHash ? 1 : 0;
    }
    std::printf("[PresentationDrawList.coreGroup] scenarios=%zu matched=%d\n", scenarios.size(), matched);
    CHECK(matched == static_cast<int>(scenarios.size()));
}

TEST_CASE("PresentationDrawList.TheGroupedListDrawsEveryA18CallOnce", "[CharacterViz][PresentationDrawList]")
{
    using namespace presentationDrawListTest;
    using namespace presentationDrawListGroups;
    const std::vector<ScenarioGroups> scenarios = groupsOfEveryScenario();
    REQUIRE(scenarios.size() == std::size(kA18ListPins));
    int matched = 0;
    for (const ScenarioGroups& groups : scenarios)
    {
        INFO(groups.name);
        const A18ListPin* pin = nullptr;
        for (const A18ListPin& row : kA18ListPins)
            pin = groups.name == row.name ? &row : pin;
        REQUIRE(pin != nullptr);
        CHECK(groups.calls == pin->calls);
        CHECK(groups.multiset == pin->multiset);
        matched += groups.calls == pin->calls && groups.multiset == pin->multiset ? 1 : 0;
    }
    std::printf("[PresentationDrawList.multiset] scenarios=%zu matched=%d\n", scenarios.size(), matched);
    CHECK(matched == static_cast<int>(scenarios.size()));
}

TEST_CASE("PresentationDrawList.AnArcIsGroundFrameRenderersSweep", "[CharacterViz][PresentationDrawList]")
{
    using namespace presentationDrawListTest;
    struct LineSink
    {
        std::vector<glm::vec3>* points = nullptr;
        void drawLine(const glm::vec3& start, const glm::vec3& end, unsigned int, float) const
        {
            points->push_back(start);
            points->push_back(end);
        }
    };
    const glm::vec3 center(0.f);
    float worst = 0.f;
    int compared = 0;
    for (const float degrees : {0.f, 37.f, 90.f, 200.f, 300.f})
    {
        for (const float halfAngle : {0.1f, 0.6f, 1.4f})
        {
            const glm::vec3 direction = aimAtDegrees(degrees) * 2.f;
            std::vector<glm::vec3> swept;
            dAttackVisualizationUtils::GroundFrameRenderer<LineSink>(LineSink{&swept}, center, simFrame::kUp)
                .drawCircleArc(center, direction, 1.5f, halfAngle, 2u, 0.03f);
            vizDrawList::VizDrawList list;
            vizDrawList::DrawListRenderer(list, kOwnKey).drawCircleArc(center, direction, 1.5f, halfAngle, 2u, 0.03f);
            REQUIRE(list.arcs().size() == 1u);
            REQUIRE(list.lines().size() == vizDrawList::kArcSegments);
            REQUIRE(swept.size() == 2u * vizDrawList::kArcSegments);
            for (std::size_t i = 0; i < list.lines().size(); ++i)
            {
                worst = std::max(worst, glm::length(list.lines()[i].start - swept[2u * i]));
                worst = std::max(worst, glm::length(list.lines()[i].end - swept[2u * i + 1u]));
                compared += 2;
            }
        }
    }
    std::printf("[PresentationDrawList.arcSweep] points=%d worst=%.3g m\n", compared, worst);
    CHECK(compared == 300);
    CHECK(worst <= 1e-5f);
}

TEST_CASE("PresentationDrawList.TheDrawListAllocatesNothingAfterWarmUp", "[CharacterViz][PresentationDrawList]")
{
    using namespace presentationDrawListTest;
    constexpr int kFrames = 120;
    std::vector<Scenario> frames;
    for (int frame = 0; frame < kFrames; ++frame)
        frames.push_back(swingScenario(frame, kOwnKey));
    std::vector<DrawListSession> sessions;
    for (const Scenario& scenario : frames)
        sessions.push_back(sessionFor(scenario));

    DrawListAllocations::count = 0u;
    CountingDrawList list;
    CountingTimedPrimitives timed;
    const std::uint64_t construction = DrawListAllocations::count;
    REQUIRE(construction > 0u);
    brawlerPresentation::BrawlerVizStates states = freshVizStates();

#if OG_PRESENTATION_DRAW_LIST_TEST_COUNTS_ENGINE_ALLOCATIONS
    {
        EngineAllocationScope probe;
        std::vector<int> control(16, 1);
        REQUIRE(probe.allocations() >= 1u);
    }
#endif

    std::uint64_t listAfterWarmUp = 0u;
    std::uint64_t engineAfterWarmUp = 0u;
    std::size_t timedSeen = 0u;
    std::size_t commands = 0u;
    for (int frame = 0; frame < kFrames; ++frame)
    {
        const std::uint64_t listBefore = DrawListAllocations::count;
        {
#if OG_PRESENTATION_DRAW_LIST_TEST_COUNTS_ENGINE_ALLOCATIONS
            EngineAllocationScope engine;
#endif
            list.clear();
            runPass(frames[static_cast<std::size_t>(frame)], CountingDrawListRenderer(list, kOwnKey),
                sessions[static_cast<std::size_t>(frame)], states);
            timed.collect(list);
            timed.advance(kFrameSeconds);
#if OG_PRESENTATION_DRAW_LIST_TEST_COUNTS_ENGINE_ALLOCATIONS
            if (frame >= 1)
                engineAfterWarmUp += engine.allocations();
#endif
        }
        if (frame >= 1)
            listAfterWarmUp += DrawListAllocations::count - listBefore;
        timedSeen = std::max(timedSeen, timed.spheres().size());
        commands += list.commands().size();
    }
    std::printf("[PresentationDrawList.allocations] frames=%d construction=%llu drawListAfterWarmUp=%llu commands=%zu timedPeak=%zu "
                "engineAllocationsAfterWarmUp=%s%llu (visualization side = engine - draw list)\n",
        kFrames, static_cast<unsigned long long>(construction), static_cast<unsigned long long>(listAfterWarmUp), commands, timedSeen,
        OG_PRESENTATION_DRAW_LIST_TEST_COUNTS_ENGINE_ALLOCATIONS ? "" : "not-counted-in-this-build ",
        static_cast<unsigned long long>(engineAfterWarmUp));
    CHECK(listAfterWarmUp == 0u);
    CHECK(list.overflowCount() == 0u);
    CHECK(timed.overflowCount() == 0u);
    CHECK(timedSeen > 0u);
    CHECK(commands > 0u);
}

TEST_CASE("PresentationDrawList.ATimedSphereLastsCeilLifetimeOverDtFrames", "[CharacterViz][PresentationDrawList]")
{
    using namespace presentationDrawListTest;
    struct Pair
    {
        float lifetime;
        float dt;
    };
    const Pair pairs[] = {{0.333f, 1.f / 60.f}, {0.333f, 1.f / 144.f}, {0.333f, 1.f / 30.f}, {0.5f, 0.125f}, {0.1f, 1.f / 60.f},
        {5.f / 60.f, 1.f / 60.f}, {0.2f, 0.07f}};
    for (const Pair& pair : pairs)
    {
        INFO("lifetime " << pair.lifetime << " dt " << pair.dt);
        vizDrawList::VizDrawList list;
        vizDrawList::TimedPrimitives timed;
        int visibleFrames = 0;
        for (int frame = 0; frame < 400; ++frame)
        {
            list.clear();
            if (frame == 0)
                vizDrawList::DrawListRenderer(list, kOwnKey).drawSphere(kRoot, 0.15f, 2u, pair.lifetime);
            timed.collect(list);
            visibleFrames += timed.spheres().empty() ? 0 : 1;
            timed.advance(pair.dt);
        }
        const int expected = static_cast<int>(std::ceil(static_cast<double>(pair.lifetime) / static_cast<double>(pair.dt) - 1e-4));
        CHECK(visibleFrames == expected);
    }
}

TEST_CASE("PresentationDrawList.TimedSpheresDeduplicateAcrossFrames", "[CharacterViz][PresentationDrawList]")
{
    using namespace presentationDrawListTest;
    vizDrawList::VizDrawList list;
    vizDrawList::TimedPrimitives timed;
    const float lifetime = 0.333f;
    const int ceilFrames = static_cast<int>(std::ceil(lifetime / kFrameSeconds));
    int visibleFrames = 0;
    std::size_t peak = 0u;
    for (int frame = 0; frame < 120; ++frame)
    {
        list.clear();
        if (frame < 3)
        {
            vizDrawList::DrawListRenderer(list, kOwnKey).drawSphere(kRoot, 0.15f, 2u, lifetime);
            vizDrawList::DrawListRenderer(list, kOwnKey + 1u).drawSphere(kRoot, 0.15f, 2u, lifetime);
        }
        if (frame == 1)
            vizDrawList::DrawListRenderer(list, kOwnKey).drawSphere(kRoot + simFrame::kUp, 0.15f, 2u, lifetime);
        vizDrawList::DrawListRenderer(list, kOwnKey).drawSphere(kRoot, 0.5f, 0u, 0.f);
        vizDrawList::DrawListRenderer(list, kOwnKey).drawSphere(kRoot, 0.5f, 0u, -1.f);
        timed.collect(list);
        peak = std::max(peak, timed.spheres().size());
        bool first = false;
        for (const vizDrawList::TimedSphere& sphere : timed.spheres())
            first = first || sphere.center == kRoot;
        visibleFrames += first ? 1 : 0;
        timed.advance(kFrameSeconds);
    }
    CHECK(peak == 2u);
    CHECK(visibleFrames == 2 + ceilFrames);
    CHECK(timed.spheres().empty());
}

TEST_CASE("PresentationDrawList.CapacitiesHoldTheCasesAndAnEightBrawlerFrame", "[CharacterViz][PresentationDrawList]")
{
    using namespace presentationDrawListTest;
    const vizDrawList::VizDrawListCapacity measuring = vizDrawList::scaled(vizDrawList::kDefaultCapacity, 4u);
    vizDrawList::VizDrawListCapacity perBrawler{};
    std::string heaviest;
    std::uint32_t heaviestVertices = 0u;
    for (const Scenario& scenario : allScenarios())
    {
        vizDrawList::VizDrawList list(measuring);
        runPass(scenario, vizDrawList::DrawListRenderer(list, kOwnKey));
        INFO(scenario.name);
        CHECK(list.overflowCount() == 0u);
        perBrawler = maxOf(perBrawler, list.usage());
        if (list.usage().vertices > heaviestVertices)
        {
            heaviestVertices = list.usage().vertices;
            heaviest = scenario.name;
        }
    }
    for (int frame = 0; frame < 120; ++frame)
    {
        vizDrawList::VizDrawList list(measuring);
        runPass(swingScenario(frame, kOwnKey), vizDrawList::DrawListRenderer(list, kOwnKey));
        CHECK(list.overflowCount() == 0u);
        perBrawler = maxOf(perBrawler, list.usage());
    }
    vizDrawList::VizDrawListCapacity crowdPeak{};
    Crowd crowd;
    vizDrawList::VizDrawList crowdList(measuring);
    vizDrawList::VizDrawList defaultList;
    for (int frame = 0; frame < 120; ++frame)
    {
        setCrowdFrame(crowd, frame);
        crowdList.clear();
        drawCrowd(crowd, [&crowdList](unsigned int key) { return vizDrawList::DrawListRenderer(crowdList, key); });
        CHECK(crowdList.overflowCount() == 0u);
        crowdPeak = maxOf(crowdPeak, crowdList.usage());
        setCrowdFrame(crowd, frame);
        defaultList.clear();
        drawCrowd(crowd, [&defaultList](unsigned int key) { return vizDrawList::DrawListRenderer(defaultList, key); });
        CHECK(defaultList.overflowCount() == 0u);
    }
    printCapacity("perBrawlerPeak", perBrawler);
    printCapacity("eightBrawlerPeak", crowdPeak);
    printCapacity("kPerBrawlerCapacity", vizDrawList::kPerBrawlerCapacity);
    printCapacity("kDefaultCapacity", vizDrawList::kDefaultCapacity);
    std::printf("[PresentationDrawList.capacity] heaviest case %s (%u vertices)\n", heaviest.c_str(), heaviestVertices);
    CHECK(fits(perBrawler, vizDrawList::kPerBrawlerCapacity));
    CHECK(fits(crowdPeak, vizDrawList::kDefaultCapacity));
}

TEST_CASE("PresentationDrawList.AFullListRefusesWholeCommandsAndCountsThem", "[CharacterViz][PresentationDrawList]")
{
    using namespace presentationDrawListTest;
    vizDrawList::VizDrawList list(vizDrawList::VizDrawListCapacity{3u, 4u, 4u, 12u, 1u, 1u, 1u, 1u, 1u});
    const vizDrawList::DrawListRenderer renderer(list, kOwnKey);
    renderer.drawCircleArc(kRoot, simFrame::kForward, 1.f, 0.5f, 2u, 0.03f);
    renderer.drawCircleArc(kRoot, simFrame::kForward, 1.f, 0.5f, 2u, 0.03f);
    renderer.drawMesh({kRoot, kRoot, kRoot, kRoot, kRoot}, {0u, 1u, 2u}, 1u, 45u);
    renderer.drawTriangle(kRoot, kRoot, kRoot, 1u);
    renderer.drawSphere(kRoot, 0.1f, 2u);
    renderer.drawSphere(kRoot, 0.1f, 2u);
    renderer.drawLine(kRoot, kRoot, 3u, 0.01f);
    CHECK(list.overflowCount() == 4u);
    CHECK(list.commands().size() == 3u);
    CHECK(list.arcs().size() == 1u);
    CHECK(list.lines().size() == vizDrawList::kArcSegments);
    CHECK(list.batches().size() == 1u);
    CHECK(list.vertices().size() == 3u);
    CHECK(list.spheres().size() == 1u);
    list.clear();
    CHECK(list.overflowCount() == 0u);
    CHECK(list.commands().empty());
}

TEST_CASE("PresentationDrawList.Timing", "[.][PresentationDrawListTiming]")
{
    using namespace presentationDrawListTest;
    constexpr int kWarmUp = 60;
    constexpr int kFrames = 2000;
    Crowd crowd;
    vizDrawList::VizDrawList list;
    std::vector<double> withList;
    std::vector<double> withNull;
    std::vector<double> decodeTimes;
    std::size_t commands = 0u;
    NullRenderer sink;
    for (int frame = 0; frame < kWarmUp + kFrames; ++frame)
    {
        setCrowdFrame(crowd, frame % 120);
        const auto t0 = std::chrono::steady_clock::now();
        drawCrowd(crowd, [](unsigned int) { return NullRenderer{}; });
        const auto t1 = std::chrono::steady_clock::now();
        list.clear();
        drawCrowd(crowd, [&list](unsigned int key) { return vizDrawList::DrawListRenderer(list, key); });
        const auto t2 = std::chrono::steady_clock::now();
        vizDrawList::replay(list, sink);
        const auto t3 = std::chrono::steady_clock::now();
        if (frame >= kWarmUp)
        {
            withNull.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());
            withList.push_back(std::chrono::duration<double, std::micro>(t2 - t1).count());
            decodeTimes.push_back(std::chrono::duration<double, std::micro>(t3 - t2).count());
            commands += list.commands().size();
        }
    }
    std::vector<double> encode;
    for (std::size_t i = 0; i < withList.size(); ++i)
        encode.push_back(withList[i] - withNull[i]);
    const auto stat = [](std::vector<double> values, double quantile) {
        std::sort(values.begin(), values.end());
        return values[static_cast<std::size_t>(quantile * static_cast<double>(values.size() - 1u))];
    };
    std::printf("[PresentationDrawList.timing] brawlers=%u frames=%d commandsPerFrame=%.1f passWithNullRenderer median=%.2f p99=%.2f us; "
                "passWithDrawList median=%.2f p99=%.2f us; encode(added) median=%.2f p99=%.2f us; decode(replay) median=%.2f p99=%.2f us\n",
        kCrowdSize, kFrames, static_cast<double>(commands) / kFrames, stat(withNull, 0.5), stat(withNull, 0.99), stat(withList, 0.5),
        stat(withList, 0.99), stat(encode, 0.5), stat(encode, 0.99), stat(decodeTimes, 0.5), stat(decodeTimes, 0.99));
    CHECK(list.overflowCount() == 0u);
}

#endif // WITH_LOW_LEVEL_TESTS
