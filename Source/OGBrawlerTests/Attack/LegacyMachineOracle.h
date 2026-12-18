#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include <vector>
#include "glm/vec3.hpp"
#include "glm/common.hpp"
#include <glm/gtc/quaternion.hpp>
#include "glm/gtc/matrix_transform.hpp"
#include "glm/mat3x3.hpp"
#include "OGBrawler/Attacks/Radial/DAttackRadialSequence.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attack/AttackId.h"
#include "OGBrawler/Attack/HitReaction.h"
#include "OGBrawler/Attacks/Radial/DAttackDirectionClassifier.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/BrawlerCharacterBindings.h"
#include "OGBrawler/Attack/HitRoutingDerivedState.h"
#include "OGBrawler/BrawlerSyncedPlayerInput.h"
#include "OGBrawler/BrawlerGroundFrame.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/InputSequence/GameMotions.h"
#include "OGSimulation/SimulationDependencies.h"
#include "OGSimulation/SimulationComparisonGlm.h"
#include "OGSimulation/SimulationFieldDescriptors.h"
#include "OGSimulation/OGAssert.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SurfaceFrame.h"
#include "OGSimulation/SimTrig.h"
#include "OGBrawler/OGBrawlerLog.h"

namespace legacyMachine
{

static constexpr float kHadoukenCommitmentSeconds = 0.74167f;

static constexpr float kHitFlinchDuration = 0.3f;


#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

enum class DAttackState
{
	Attacking,
	Idle,
	GuardFlinch,
	HitFlinch,
};

inline constexpr unsigned char kDAttackStateCount = 4u;

} // namespace legacyMachine

class DAttackRadialSequence;

namespace legacyMachine
{

namespace dAttackMachineSimulation
{

struct PlayerInputView
{
	glm::vec3 aimDirection{};
	bool attackLeft = false;
	bool attackRight = false;
	glm::vec2 moveDirection{};
	glm::vec3 moveDirectionWorld{};
	uint32_t triggeredActionId = 0;

	static PlayerInputView from(const simulatableBrawler::SyncedPlayerInput& in)
	{
		return PlayerInputView{
			.aimDirection = in.aimDirection,
			.attackLeft = in.attackLeft,
			.attackRight = in.attackRight,
			.moveDirection = in.moveStick,
			.moveDirectionWorld = in.moveDirectionWorld,
			.triggeredActionId = in.triggeredActionId };
	}
};

inline bool wantsHeldProjectile(const PlayerInputView& playerInput)
{
	return playerInput.attackRight
		&& inputSequence::stickMatchesStep(playerInput.moveDirectionWorld, playerInput.aimDirection,
			kBackShortcutStep, brawlerAttack::kMoveMagnitudeEpsilon);
}

inline bool wantsProjectile(const PlayerInputView& playerInput)
{
	return playerInput.triggeredActionId == inputSequence::kHadoukenActionId
		|| wantsHeldProjectile(playerInput);
}

inline constexpr unsigned int kRightFollowUpSequenceId = 2u;
inline constexpr unsigned int kLeftFollowUpSequenceId = 3u;

constexpr unsigned int followUpSequenceFor(unsigned int activeSequence, unsigned int pressedSequence)
{
	if (pressedSequence == dAttackDirection::kRightSequenceId
		&& (activeSequence == dAttackDirection::kRightSequenceId || activeSequence == kRightFollowUpSequenceId))
		return kRightFollowUpSequenceId;
	if (pressedSequence == dAttackDirection::kLeftSequenceId
		&& (activeSequence == dAttackDirection::kLeftSequenceId || activeSequence == kLeftFollowUpSequenceId))
		return kLeftFollowUpSequenceId;
	return InvalidAttackSequenceId;
}

static_assert(followUpSequenceFor(dAttackDirection::kRightSequenceId, dAttackDirection::kRightSequenceId) == kRightFollowUpSequenceId
	&& followUpSequenceFor(kRightFollowUpSequenceId, dAttackDirection::kRightSequenceId) == kRightFollowUpSequenceId
	&& followUpSequenceFor(dAttackDirection::kLeftSequenceId, dAttackDirection::kLeftSequenceId) == kLeftFollowUpSequenceId
	&& followUpSequenceFor(kLeftFollowUpSequenceId, dAttackDirection::kLeftSequenceId) == kLeftFollowUpSequenceId,
	"followUpSequenceFor: a same-side press during the right swing (0) or its follow-up (2) queues 2, and during "
	"the left swing (1) or its follow-up (3) queues 3, whichever button was pressed. Replaces the button-keyed "
	"follow-up test in integrate3 (attackLeft with 0/2 -> 2, attackRight with 1/3 -> 3), removed by "
	"og-attackstatetransition-cleanup task 2.");

static_assert([] {
	constexpr unsigned int ids[] = { 0u, 1u, 2u, 3u, 4u, InvalidAttackSequenceId, kHadoukenSequenceSentinel };
	unsigned int followUps = 0u;
	for (const unsigned int active : ids)
		for (const unsigned int pressed : ids)
			followUps += followUpSequenceFor(active, pressed) != InvalidAttackSequenceId ? 1u : 0u;
	return followUps == 4u
		&& followUpSequenceFor(kHadoukenSequenceSentinel, dAttackDirection::kLeftSequenceId) == InvalidAttackSequenceId
		&& followUpSequenceFor(kHadoukenSequenceSentinel, dAttackDirection::kRightSequenceId) == InvalidAttackSequenceId
		&& followUpSequenceFor(dAttackDirection::kForwardSequenceId, dAttackDirection::kForwardSequenceId) == InvalidAttackSequenceId;
}(), "followUpSequenceFor has exactly four follow-up rows (right 0/2 -> 2, left 1/3 -> 3): the opposite side, the "
	"forward swing (4), no swing and the Hadouken sentinel map to InvalidAttackSequenceId, so the first side swing "
	"after a projectile is never a follow-up. Replaces the button-keyed follow-up test removed by "
	"og-attackstatetransition-cleanup task 2.");

inline unsigned int followUpPressSequence(const PlayerInputView& playerInput)
{
	if (!playerInput.attackLeft && !playerInput.attackRight)
		return InvalidAttackSequenceId;
	return wantsProjectile(playerInput)
		? InvalidAttackSequenceId
		: dAttackDirection::classify(
			playerInput.aimDirection,
			glm::vec3(playerInput.moveDirectionWorld),
			glm::vec2(playerInput.moveDirection));
}

template <typename PhysicsAdapterType>
class IntegrationUtils
{
public:
	IntegrationUtils(float deltaTime,
		uint32_t currentTick,
		const std::vector<DAttackRadialSequence>& attackSequences,
		PhysicsAdapterType& physicsAdapter,
		const brawlerProjectileSimulation::StaticData& projectileStaticData)
		: deltaTime(deltaTime)
		, m_currentTick(currentTick)
		, attackSequences(attackSequences)
		, m_physicsAdapter(physicsAdapter)
		, m_projectileStaticData(projectileStaticData)
	{}

	float getDeltaTime() const { return deltaTime; }
	uint32_t getCurrentTick() const { return m_currentTick; }
	const std::vector<DAttackRadialSequence>& getAttackSequences() const { return attackSequences; }
	PhysicsAdapterType& getPhysicsAdapter() const { return m_physicsAdapter; }
	const brawlerProjectileSimulation::StaticData& getProjectileStaticData() const { return m_projectileStaticData; }

private:
	float deltaTime;
	uint32_t m_currentTick;
	const std::vector<DAttackRadialSequence>& attackSequences;
	PhysicsAdapterType& m_physicsAdapter;
	const brawlerProjectileSimulation::StaticData& m_projectileStaticData;
};

inline uint32_t swingTickCount(float duration, float dt)
{
	OG_CHECK(duration > 0.f && dt > 0.f,
		"dAttackMachineSimulation::swingTickCount - a non-positive duration or step would not "
		"terminate. `duration` comes from DAttackRadialSequence::getDuration() (authored data, "
		"plus the appended zero-velocity point) and `dt` from the fixed sim step; a zero in "
		"either is a construction error, not wire input.");

	float t = 0.f;
	uint32_t k = 0u;
	while (t < duration)
	{
		t = t + dt;
		++k;
	}
	return k;
}

template <typename PhysicsAdapterType>
using AllInput = SimulationAllInput<PlayerInputView, IntegrationUtils<PhysicsAdapterType>>;

class State
{
public:
	DAttackState m_currentState = DAttackState::Idle;
	float m_timeInCurrentState = 0.f;
	unsigned int m_activeAttackSequence = InvalidAttackSequenceId;
	unsigned int m_queuedAttackSequence = InvalidAttackSequenceId;
	HitReactionKind m_hitReaction = HitReactionKind::Stun;
	float m_flinchDuration = kHitFlinchDuration;
	uint32_t m_attackEndTick = 0u;
};

struct Dependencies {
	using Owned = OwnedDeps<dAttackMachineSimulation::State>;
	using External = ExternalDeps<
		const dAttackRadialSimulation::State&,
		dAttackRadialSimulation::InitialConditions&,
		brawlerProjectileSimulation::InitialConditions&>;
	using InputType = dAttackMachineSimulation::PlayerInputView;
	Owned owned;
	External external;
};

namespace {

template <typename PhysicsAdapterType>
void setRadialSimulationInitialConditions(float deltaTime,
	const AllInput<PhysicsAdapterType>& input,
	dAttackRadialSimulation::InitialConditions& attackIntialConditions,
	State& state,
	const brawlerGround::GroundSample& ground)
{
	attackIntialConditions.activeAttackSequence = state.m_activeAttackSequence;

	const glm::vec3 aimDirection = glm::normalize(simFrame::flatten(
		surfaceFrame::tiltFromSurface(ground.normal, input.getPlayerInput().aimDirection)));
	constexpr glm::vec3 defaultForward = simFrame::kForward;
	constexpr glm::vec3 aimFallbackAxis = simFrame::withHeight(glm::vec3(0.f), -1.f);
	static_assert(simFrameDetail::sameBits(aimFallbackAxis, glm::vec3(0.f, -1.f, 0.f)),
	    "aimFallbackAxis must stay (0,-1,0) with +0 zeros: it is the turn axis inside the near-pole band, fed to the toAngleAxis round trip whose axis is the radial's InitialConditions::initialAimRotationAxis, a wire field (-Y in the band, +Y exactly on the poles since og-ground-aligned-attacks task 14b). "
	    "Not simFrame::kTurnAxis or kUp: they are +Y since og-sim-metres-yup task 26, and rotate(a, +Y) is rotate(-a, -Y), a mirrored swing pose and, inside the band, a sign-flipped stored axis. "
	    "Not -simFrame::kUp or kUp * -1.f: their -0 zeros are other input bits to the round trip (a test-side copy at og-ground-aligned-attacks task 14b gave the same output for both; this assert keeps the input exact rather than relying on that). "
	    "Was the chart-P simFrame::kTurnAxis.");
	const float aimDot = glm::dot(aimDirection, defaultForward);
	const float aimAngle = simTrig::acos(aimDot);
	const bool aimEqualsForward = glm::abs(glm::abs(aimDot) - 1.f) < 0.0001f;
	const glm::vec3 aimRotationAxis = [&aimEqualsForward, &aimFallbackAxis, &defaultForward, &aimDirection]() {
		if (aimEqualsForward)
			return aimFallbackAxis;
		else
			return glm::normalize(glm::cross(defaultForward, aimDirection));
	}();

	const surfaceFrame::AngleAxis swingFrame = surfaceFrame::toAngleAxis(surfaceFrame::tiltMatrix(ground.normal)
		* glm::mat3(simTrig::rotate(glm::mat4(1.f), aimAngle, aimRotationAxis)));
	attackIntialConditions.initialAimAngle = swingFrame.angle;
	attackIntialConditions.initialAimRotationAxis = swingFrame.axis;
}
}

template <typename PhysicsAdapterType>
void integrate(float deltaTime, 
	const AllInput<PhysicsAdapterType>& input,
	const dAttackRadialSimulation::State& attackState, 
	dAttackRadialSimulation::InitialConditions& attackIntialConditions,  
	State& state)
{
	state.m_timeInCurrentState += deltaTime;

	const PlayerInputView& playerInput = input.getPlayerInput();

	const bool inboundHit_PLACEHOLDER = false;
	if (inboundHit_PLACEHOLDER && state.m_currentState != DAttackState::HitFlinch)
	{
		state.m_currentState = DAttackState::HitFlinch; state.m_timeInCurrentState = 0.f;
		state.m_activeAttackSequence = InvalidAttackSequenceId;
		state.m_queuedAttackSequence = InvalidAttackSequenceId;
		attackIntialConditions.activeAttackSequence = InvalidAttackSequenceId;
	}

	switch (state.m_currentState)
	{
	case DAttackState::Idle:
	{
		if (playerInput.attackLeft && playerInput.attackRight)
		{
			state.m_activeAttackSequence = 4;
		}
		else if (playerInput.attackLeft)
		{
			state.m_activeAttackSequence = 0;
		}
		else if (playerInput.attackRight)
		{
			state.m_activeAttackSequence = 1;
		}
		
		if (state.m_activeAttackSequence != InvalidAttackSequenceId)
		{
			state.m_currentState = DAttackState::Attacking; state.m_timeInCurrentState = 0.f;

			setRadialSimulationInitialConditions(deltaTime, input, attackIntialConditions, state, brawlerGround::GroundSample{});
		}

		break;
	}
	case DAttackState::Attacking:
	{
		const bool guardBlocked_PLACEHOLDER = false;
		if (guardBlocked_PLACEHOLDER)
		{
			state.m_currentState = DAttackState::GuardFlinch; state.m_timeInCurrentState = 0.f;
			state.m_activeAttackSequence = InvalidAttackSequenceId;
			state.m_queuedAttackSequence = InvalidAttackSequenceId;
			attackIntialConditions.activeAttackSequence = InvalidAttackSequenceId;
		}

		if (playerInput.attackLeft && playerInput.attackRight)
		{
			if (attackState.attackTimer < 0.1)
			{
				state.m_queuedAttackSequence = InvalidAttackSequenceId;
				state.m_activeAttackSequence = 4;

				setRadialSimulationInitialConditions(deltaTime, input, attackIntialConditions, state, brawlerGround::GroundSample{});
			}
			else if (attackState.attackTimer > 0.3)
			{
				state.m_queuedAttackSequence = 4;
			}
		}

		if (attackState.attackTimer > 0.3 && state.m_queuedAttackSequence == InvalidAttackSequenceId)
		{
			if (playerInput.attackLeft && (attackIntialConditions.activeAttackSequence == 0 || attackIntialConditions.activeAttackSequence == 2))
				state.m_queuedAttackSequence = 2;
			if (playerInput.attackRight && (attackIntialConditions.activeAttackSequence == 1 || attackIntialConditions.activeAttackSequence == 3))
				state.m_queuedAttackSequence = 3;

		}

		if (attackState.currenSequenceId == InvalidAttackSequenceId)
		{
			if (state.m_queuedAttackSequence != InvalidAttackSequenceId)
			{
				state.m_activeAttackSequence = state.m_queuedAttackSequence;
				state.m_queuedAttackSequence = InvalidAttackSequenceId;

				setRadialSimulationInitialConditions(deltaTime, input, attackIntialConditions, state, brawlerGround::GroundSample{});
			}
			else
			{
				state.m_activeAttackSequence = InvalidAttackSequenceId;
				state.m_currentState = DAttackState::Idle; state.m_timeInCurrentState = 0.f;
				attackIntialConditions.activeAttackSequence = InvalidAttackSequenceId;
			}
		}

		break;
	}
	case DAttackState::GuardFlinch:
	{
		const float guardFlinchDuration = 0.3f;
		if (state.m_timeInCurrentState > guardFlinchDuration)
		{
			state.m_currentState = DAttackState::Idle; state.m_timeInCurrentState = 0.f;
		}
		break;
	}
	case DAttackState::HitFlinch:
	{
		if (state.m_timeInCurrentState > state.m_flinchDuration)
		{
			state.m_currentState = DAttackState::Idle; state.m_timeInCurrentState = 0.f;
		}
		break;
	}
	default:
		break;
	}
}



template <typename PhysicsAdapterType>
void integrate2(float deltaTime,
	const AllInput<PhysicsAdapterType>& input,
	const dAttackRadialSimulation::State& attackState,
	dAttackRadialSimulation::InitialConditions& attackIntialConditions,
	State& state)
{
	state.m_timeInCurrentState += deltaTime;

	const PlayerInputView& playerInput = input.getPlayerInput();

	const bool inboundHit_PLACEHOLDER = false;
	if (inboundHit_PLACEHOLDER && state.m_currentState != DAttackState::HitFlinch)
	{
		state.m_currentState = DAttackState::HitFlinch; state.m_timeInCurrentState = 0.f;
		state.m_activeAttackSequence = InvalidAttackSequenceId;
		state.m_queuedAttackSequence = InvalidAttackSequenceId;
		attackIntialConditions.activeAttackSequence = InvalidAttackSequenceId;
	}

	switch (state.m_currentState)
	{
	case DAttackState::Idle:
	{
		if (playerInput.attackLeft && playerInput.moveDirection.y > 0.5f)
		{
			state.m_activeAttackSequence = 4;
		}
		else if (playerInput.attackLeft && playerInput.moveDirection.x > 0.5f)
		{
			state.m_activeAttackSequence = 0;
		}
		else if (playerInput.attackLeft && playerInput.moveDirection.x < -0.5f)
		{
			state.m_activeAttackSequence = 1;
		}

		if (state.m_activeAttackSequence != InvalidAttackSequenceId)
		{
			state.m_currentState = DAttackState::Attacking; state.m_timeInCurrentState = 0.f;

			setRadialSimulationInitialConditions(deltaTime, input, attackIntialConditions, state, brawlerGround::GroundSample{});
		}

		break;
	}
	case DAttackState::Attacking:
	{
		const bool guardBlocked_PLACEHOLDER = false;
		if (guardBlocked_PLACEHOLDER)
		{
			state.m_currentState = DAttackState::GuardFlinch; state.m_timeInCurrentState = 0.f;
			state.m_activeAttackSequence = InvalidAttackSequenceId;
			state.m_queuedAttackSequence = InvalidAttackSequenceId;
			attackIntialConditions.activeAttackSequence = InvalidAttackSequenceId;
		}

		if (playerInput.attackLeft && playerInput.attackRight)
		{
			if (attackState.attackTimer < 0.1)
			{
				state.m_queuedAttackSequence = InvalidAttackSequenceId;
				state.m_activeAttackSequence = 4;

				setRadialSimulationInitialConditions(deltaTime, input, attackIntialConditions, state, brawlerGround::GroundSample{});
			}
			else if (attackState.attackTimer > 0.3)
			{
				state.m_queuedAttackSequence = 4;
			}
		}

		if (attackState.attackTimer > 0.3 && state.m_queuedAttackSequence == InvalidAttackSequenceId)
		{
			if (playerInput.attackLeft && (attackIntialConditions.activeAttackSequence == 0 || attackIntialConditions.activeAttackSequence == 2))
				state.m_queuedAttackSequence = 2;
			if (playerInput.attackRight && (attackIntialConditions.activeAttackSequence == 1 || attackIntialConditions.activeAttackSequence == 3))
				state.m_queuedAttackSequence = 3;

		}

		if (attackState.currenSequenceId == InvalidAttackSequenceId)
		{
			if (state.m_queuedAttackSequence != InvalidAttackSequenceId)
			{
				state.m_activeAttackSequence = state.m_queuedAttackSequence;
				state.m_queuedAttackSequence = InvalidAttackSequenceId;

				setRadialSimulationInitialConditions(deltaTime, input, attackIntialConditions, state, brawlerGround::GroundSample{});
			}
			else
			{
				state.m_activeAttackSequence = InvalidAttackSequenceId;
				state.m_currentState = DAttackState::Idle; state.m_timeInCurrentState = 0.f;
				attackIntialConditions.activeAttackSequence = InvalidAttackSequenceId;
			}
		}

		break;
	}
	case DAttackState::GuardFlinch:
	{
		const float guardFlinchDuration = 0.3f;
		if (state.m_timeInCurrentState > guardFlinchDuration)
		{
			state.m_currentState = DAttackState::Idle; state.m_timeInCurrentState = 0.f;
		}
		break;
	}
	case DAttackState::HitFlinch:
	{
		if (state.m_timeInCurrentState > state.m_flinchDuration)
		{
			state.m_currentState = DAttackState::Idle; state.m_timeInCurrentState = 0.f;
		}
		break;
	}
	default:
		break;
	}
}

#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(push)
#pragma warning(error: 4062)
#endif
constexpr const char* dAttackStateName(DAttackState s)
{
	switch (s)
	{
		case DAttackState::Idle:        return "Idle";
		case DAttackState::Attacking:   return "Attacking";
		case DAttackState::GuardFlinch: return "GuardFlinch";
		case DAttackState::HitFlinch:   return "HitFlinch";
	}
	return "?";
}
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(pop)
#endif

static_assert([] {
	for (int i = 0; i < kDAttackStateCount; ++i)
		if (dAttackStateName(static_cast<DAttackState>(i))[0] == '?')
			return false;
	return dAttackStateName(static_cast<DAttackState>(kDAttackStateCount))[0] == '?';
}(), "kDAttackStateCount must equal the number of DAttackState enumerators, and dAttackStateName "
	"must name every one ('?' is only the out-of-range fallback): add a state, its name and the "
	"count together. C4062 is an error on MSVC around dAttackStateName, so an unnamed state fails "
	"there first. Replaces the comment that kept the count ADJACENT to the enum so a missed bump "
	"would be visible.");

static_assert([] {
	for (int i = 0; i <= kDAttackStateCount; ++i)
	{
		std::size_t length = 0;
		for (const char* c = dAttackStateName(static_cast<DAttackState>(i)); *c != '\0'; ++c)
			++length;
		if (length > ::ogblog::kMaxStringArgBytes)
			return false;
	}
	return true;
}(), "a dAttackStateName exceeds ogblog::kMaxStringArgBytes; the OGBLOG_G clip check no longer bounds the [Machine.*] lines that print it");

template <typename PhysicsAdapterType>
void launchHadouken(float deltaTime,
	const AllInput<PhysicsAdapterType>& input,
	Dependencies& deps,
	const simulatableBrawler::CharacterBindings& characterBindings,
	dAttackRadialSimulation::InitialConditions& attackIntialConditions,
	State& state,
	const brawlerGround::GroundSample& ground)
{
	const PlayerInputView& playerInput = input.getPlayerInput();
	const DAttackState fromState = state.m_currentState;

	brawlerProjectileSimulation::InitialConditions& projectileIC =
		deps.external.edit<brawlerProjectileSimulation::InitialConditions>();
	const brawlerProjectileSimulation::StaticData& projSD =
		input.getIntegrationUtils().getProjectileStaticData();
	const glm::vec3 parentPosition = glm::vec3(
		input.getIntegrationUtils().getPhysicsAdapter().getBodyTransform(
			characterBindings.capsuleBodyId)[3]);

	constexpr glm::vec3 aimFallback = simFrame::kForward;
	const glm::vec3 aimXYraw = simFrame::flatten(surfaceFrame::tiltFromSurface(ground.normal, playerInput.aimDirection));
	const glm::vec3 aimXY = (glm::length(aimXYraw) < 0.0001f)
		? aimFallback
		: glm::normalize(aimXYraw);
	const glm::vec3 launchDir = surfaceFrame::tiltToSurface(ground.normal, aimXY);

	projectileIC.spawnRequestPending = 1;
	projectileIC.spawnPos = parentPosition
		+ launchDir * projSD.spawnForwardOffset
		+ surfaceFrame::tiltToSurface(ground.normal, simFrame::withHeight(glm::vec3(0.f), projSD.spawnHeightOffset));
	projectileIC.spawnDir = launchDir;

	state.m_activeAttackSequence = kHadoukenSequenceSentinel;
	attackIntialConditions.activeAttackSequence = kHadoukenSequenceSentinel;
	state.m_currentState = DAttackState::Attacking;
	state.m_timeInCurrentState = 0.f;

	const uint32_t currentTick = input.getIntegrationUtils().getCurrentTick();
	state.m_attackEndTick =
		currentTick + swingTickCount(kHadoukenCommitmentSeconds, deltaTime);
	OG_CHECK(state.m_attackEndTick > currentTick,
		"dAttackMachineSimulation::launchHadouken - the Hadouken commitment must be at "
		"least one tick long; swingTickCount returns at least 1 for any positive "
		"duration, so this can only fire if kHadoukenCommitmentSeconds went "
		"non-positive.");

	if (fromState == DAttackState::Attacking)
	{
		OGBLOG_G("[Machine.transition] Attacking -> Attacking (Hadouken repeat, projectile spawn "
			"requested) endTick=%u", state.m_attackEndTick);
	}
	else
	{
		OGBLOG_G("[Machine.transition] Idle -> Attacking (Hadouken, projectile spawn "
			"requested) endTick=%u", state.m_attackEndTick);
	}
}

template <typename PhysicsAdapterType>
void integrate3(float deltaTime,
	const AllInput<PhysicsAdapterType>& input,
	Dependencies deps,
	const simulatableBrawler::CharacterBindings& characterBindings,
	const brawlerHitRouting::derivedState::InboundHit& inboundHit,
	const brawlerGround::GroundSample& ground)
{
	const dAttackRadialSimulation::State& attackState = deps.external.get<dAttackRadialSimulation::State>();
	dAttackRadialSimulation::InitialConditions& attackIntialConditions = deps.external.edit<dAttackRadialSimulation::InitialConditions>();
	State& state = deps.owned.edit<State>();

	state.m_timeInCurrentState += deltaTime;

	const PlayerInputView& playerInput = input.getPlayerInput();

	OGBLOG_G("[Machine.integrate] state=%s activeSeq=%u queuedSeq=%u attackState.curSeq=%u attackState.timer=%.4f L=%d R=%d",
		dAttackStateName(state.m_currentState), state.m_activeAttackSequence, state.m_queuedAttackSequence,
		attackState.currenSequenceId, attackState.attackTimer,
		playerInput.attackLeft ? 1 : 0, playerInput.attackRight ? 1 : 0);

	if (inboundHit.wasHitThisTick)
	{
		OGBLOG_G("[Machine.transition] %s -> HitFlinch (inbound hit, reaction=%u dwell=%.4f)",
			dAttackStateName(state.m_currentState),
			static_cast<unsigned int>(inboundHit.reactionKind), inboundHit.flinchDuration);
		state.m_currentState = DAttackState::HitFlinch; state.m_timeInCurrentState = 0.f;
		state.m_hitReaction = inboundHit.reactionKind;
		state.m_flinchDuration = inboundHit.flinchDuration;
		state.m_activeAttackSequence = InvalidAttackSequenceId;
		state.m_queuedAttackSequence = InvalidAttackSequenceId;
		attackIntialConditions.activeAttackSequence = InvalidAttackSequenceId;
	}

	switch (state.m_currentState)
	{
	case DAttackState::Idle:
	{
		if (wantsProjectile(playerInput))
		{
			launchHadouken(deltaTime, input, deps, characterBindings, attackIntialConditions, state, ground);
			break;
		}

		if(playerInput.attackLeft || playerInput.attackRight)
		{
			state.m_activeAttackSequence = dAttackDirection::classify(
				playerInput.aimDirection,
				glm::vec3(playerInput.moveDirectionWorld),
				glm::vec2(playerInput.moveDirection));

			if (state.m_activeAttackSequence != InvalidAttackSequenceId)
			{
				const uint32_t currentTick = input.getIntegrationUtils().getCurrentTick();
				state.m_attackEndTick = currentTick + swingTickCount(
					input.getIntegrationUtils()
						.getAttackSequences()[state.m_activeAttackSequence].getDuration(),
					deltaTime) + 1u;
				OG_CHECK(state.m_attackEndTick > currentTick,
					"dAttackMachineSimulation::integrate3 - the attack end tick must be in the "
					"future on the tick it is written (swingTickCount returns at least 1 for any "
					"positive duration). A value at or before the current tick reaches the movement "
					"sub-sim as a stopped slide.");
				OGBLOG_G("[Machine.transition] Idle -> Attacking seq=%u endTick=%u",
					state.m_activeAttackSequence, state.m_attackEndTick);
				state.m_currentState = DAttackState::Attacking; state.m_timeInCurrentState = 0.f;

				setRadialSimulationInitialConditions(deltaTime, input, attackIntialConditions, state, ground);
			}

		}

		break;
	}
	case DAttackState::Attacking:
	{
		if (inboundHit.wasGuardBlockedThisTick)
		{
			OGBLOG_G("[Machine.transition] Attacking -> GuardFlinch (guard blocked)");
			state.m_currentState = DAttackState::GuardFlinch; state.m_timeInCurrentState = 0.f;
			state.m_activeAttackSequence = InvalidAttackSequenceId;
			state.m_queuedAttackSequence = InvalidAttackSequenceId;
			attackIntialConditions.activeAttackSequence = InvalidAttackSequenceId;
		}

		if (isRealAttackSequence(state.m_activeAttackSequence) && playerInput.attackLeft && playerInput.attackRight)
		{
			if (attackState.attackTimer < 0.1)
			{

				OGBLOG_G("[Machine.Attacking] dualtap restart seq=4 (timer<0.1) endTick=%u (unchanged)",
					state.m_attackEndTick);
				state.m_queuedAttackSequence = InvalidAttackSequenceId;
				state.m_activeAttackSequence = 4;

				setRadialSimulationInitialConditions(deltaTime, input, attackIntialConditions, state, ground);
			}
			else if (attackState.attackTimer > 0.3)
			{
				OGBLOG_G("[Machine.Attacking] queue seq=4 (dual,timer>0.3)");
				state.m_queuedAttackSequence = 4;
			}
		}

		if (attackState.attackTimer > 0.3 && state.m_queuedAttackSequence == InvalidAttackSequenceId)
		{
			const unsigned int followUp = followUpSequenceFor(
				attackIntialConditions.activeAttackSequence, followUpPressSequence(playerInput));
			if (followUp != InvalidAttackSequenceId)
			{
				OGBLOG_G("[Machine.Attacking] queue seq=%u (L=%d R=%d,timer>0.3,ic=%u)", followUp,
					playerInput.attackLeft ? 1 : 0, playerInput.attackRight ? 1 : 0,
					attackIntialConditions.activeAttackSequence);
				state.m_queuedAttackSequence = followUp;
			}
		}

		const bool hadoukenActive = state.m_activeAttackSequence == kHadoukenSequenceSentinel;
		const bool inHadoukenCommitment =
			hadoukenActive
			&& state.m_timeInCurrentState < kHadoukenCommitmentSeconds;

		if (hadoukenActive && !inHadoukenCommitment && wantsHeldProjectile(playerInput))
		{
			launchHadouken(deltaTime, input, deps, characterBindings, attackIntialConditions, state, ground);
		}
		else if (!inHadoukenCommitment && attackState.currenSequenceId == InvalidAttackSequenceId)
		{
			if (state.m_queuedAttackSequence != InvalidAttackSequenceId)
			{
				state.m_activeAttackSequence = state.m_queuedAttackSequence;
				state.m_queuedAttackSequence = InvalidAttackSequenceId;
				const uint32_t currentTick = input.getIntegrationUtils().getCurrentTick();
				state.m_attackEndTick = currentTick + swingTickCount(
					input.getIntegrationUtils()
						.getAttackSequences()[state.m_activeAttackSequence].getDuration(),
					deltaTime) + 1u;
				OG_CHECK(state.m_attackEndTick > currentTick,
					"dAttackMachineSimulation::integrate3 - the chained attack's end tick must be "
					"in the future on the tick it is written, for the same reason the Idle entry's "
					"must.");
				OGBLOG_G("[Machine.transition] Attacking -> Attacking (queued seq=%u) endTick=%u",
					state.m_activeAttackSequence, state.m_attackEndTick);

				setRadialSimulationInitialConditions(deltaTime, input, attackIntialConditions, state, ground);
			}
			else
			{
				OGBLOG_G("[Machine.transition] Attacking -> Idle (radial finished, no queued)");
				state.m_activeAttackSequence = InvalidAttackSequenceId;
				state.m_currentState = DAttackState::Idle; state.m_timeInCurrentState = 0.f;
				attackIntialConditions.activeAttackSequence = InvalidAttackSequenceId;
			}
		}

		break;
	}
	case DAttackState::GuardFlinch:
	{
		const float guardFlinchDuration = 0.3f;
		if (state.m_timeInCurrentState > guardFlinchDuration)
		{
			OGBLOG_G("[Machine.transition] GuardFlinch -> Idle");
			state.m_currentState = DAttackState::Idle; state.m_timeInCurrentState = 0.f;
		}
		break;
	}
	case DAttackState::HitFlinch:
	{
		if (state.m_timeInCurrentState > state.m_flinchDuration)
		{
			OGBLOG_G("[Machine.transition] HitFlinch -> Idle");
			state.m_currentState = DAttackState::Idle; state.m_timeInCurrentState = 0.f;
		}
		break;
	}
	default:
		break;
	}
}

}

} // namespace legacyMachine

template <>
struct SerializableFields<legacyMachine::dAttackMachineSimulation::State>
{
	static constexpr auto get()
	{
		using S = legacyMachine::dAttackMachineSimulation::State;
		return std::make_tuple(
			SIM_MEMBER(S, m_currentState),
			SIM_MEMBER(S, m_timeInCurrentState),
			SIM_MEMBER(S, m_activeAttackSequence),
			SIM_MEMBER(S, m_queuedAttackSequence),
			SIM_MEMBER(S, m_hitReaction),
			SIM_MEMBER(S, m_flinchDuration),
			SIM_MEMBER(S, m_attackEndTick));
	}
};

static_assert(SimulationState<legacyMachine::dAttackMachineSimulation::State>);

OGSIM_OPTIMIZE_ON



