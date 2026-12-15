#include "stdafx.h"

#include "RocketTrajectoryDrawerSystem.h"

#include "Common/MemoryTracker.h"
#include "Common/TimeManager.h"
#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "KeplerPropagator.h"
#include "ManeuverNodeHelpers.h"
#include "OrbitalPathFollowerModule.h"
#include "Physics/PhysicsAPI.h"
#include "PlanetGravityModule.h"
#include "PlanetaryBodySampledDataModule.h"
#include "PlanetarySOIManager.h"
#include "PlayerControlledRocketModule.h"
#include "RocketFlightSampledDataModule.h"
#include "RocketTrajectoryDrawConfig.h"

namespace ECSEngine
{
namespace
{
constexpr double SOILeaveFactor = 1.02;
constexpr u32 MaxLegs = 4;

vec3 ToVec3(const dvec3& value)
{
    return vec3((float)value.x, (float)value.y, (float)value.z);
}

double LegDuration(const KeplerPropagatorState& state, float hyperbolaTimeCap)
{
    if (state.FOrbitalEnergy < 0.0)
    {
        if (state.FMeanMotion <= 1e-12)
            return 0.0;
        return 2.0 * Pi_dbl() / state.FMeanMotion;
    }
    return (double)hyperbolaTimeCap;
}

struct BodyPredictor
{
    ModuleAccessor<RigidbodyModule>& FBodies;
    ModuleAccessor<PlanetaryBodySampledDataModule>& FBodySamples;
    ModuleAccessor<OrbitalPathFollowerModule>& FFollowers;

    bool Predict(const EntityId& id, double dt, dvec3& outPos, dvec3& outVel, u32 depth = 0) const
    {
        if (!id.Valid() || depth > MaxLegs)
            return false;

        const OrbitalPathFollowerModule* follower = FFollowers[id];
        if (follower != nullptr && follower->Initialized() && follower->ParentObject().Valid())
        {
            dvec3 parentPos;
            dvec3 parentVel;
            if (!Predict(follower->ParentObject(), dt, parentPos, parentVel, depth + 1))
                return false;

            const double angle = follower->MeanMotion() * (follower->CurrentTime() + dt) + (double)follower->OrbitPhase();
            const double c = Cos(angle);
            const double s = Sin(angle);
            const double radius = (double)follower->OrbitRadius();
            const double speed = follower->MeanMotion() * radius;
            outPos = parentPos + dvec3(radius * c, 0.0, radius * s);
            outVel = parentVel + dvec3(-speed * s, 0.0, speed * c);
            return true;
        }

        vec3 position;
        vec3 velocity;
        const PlanetaryBodySampledDataModule* bodySample = FBodySamples[id];
        if (bodySample != nullptr && bodySample->Sample().FbValid)
        {
            position = bodySample->Sample().FPosition;
            velocity = bodySample->Sample().FVelocity;
        }
        else
        {
            const RigidbodyModule* body = FBodies[id];
            if (body == nullptr)
                return false;
            if (!Physics::GetBodyCenterOfMass(body->BodyHandle(), position))
                return false;
            if (!Physics::GetBodyVelocity(body->BodyHandle(), velocity))
                return false;
        }

        outPos = dvec3(position.x, position.y, position.z);
        outVel = dvec3(velocity.x, velocity.y, velocity.z);
        return true;
    }

    EntityId NextParent(const EntityId& current, const dvec3& worldPos, double time) const
    {
        if (!PlanetarySOIManager::HasInstance())
            return current;

        const PlanetNode* node = PlanetarySOIManager::Instance().FindNode(current);
        if (node == nullptr)
            return current;

        if (node->FParentPlanetId.Valid() && node->FSOIRadius > 0.f)
        {
            dvec3 center;
            dvec3 velocity;
            if (Predict(current, time, center, velocity))
            {
                const double leave = (double)node->FSOIRadius * SOILeaveFactor;
                if (LengthSq(worldPos - center) > leave * leave)
                    return node->FParentPlanetId;
            }
        }

        for (const EntityId& childId : node->FPlanetChildren)
        {
            const PlanetNode* child = PlanetarySOIManager::Instance().FindNode(childId);
            if (child == nullptr || child->FSOIRadius <= 0.f)
                continue;

            dvec3 center;
            dvec3 velocity;
            if (!Predict(childId, time, center, velocity))
                continue;

            const double enter = (double)child->FSOIRadius;
            if (LengthSq(worldPos - center) <= enter * enter)
                return childId;
        }

        return current;
    }
};

void AddCross(std::vector<TrajectoryPolyline>& lines, const vec3& center, const dvec3& axisA, const dvec3& axisB, float halfLength, u32 color)
{
    if (halfLength <= 0.f)
        return;

    const vec3 a = ToVec3(axisA);
    const vec3 b = ToVec3(axisB);
    if (LengthSq(a) < 1.e-8f || LengthSq(b) < 1.e-8f)
        return;

    const vec3 armA = Normalize(a) * halfLength;
    const vec3 armB = Normalize(b) * halfLength;

    TrajectoryPolyline first;
    first.FColor = color;
    first.FbClosed = false;
    first.FPoints.push_back(center - armA);
    first.FPoints.push_back(center + armA);

    TrajectoryPolyline second;
    second.FColor = color;
    second.FbClosed = false;
    second.FPoints.push_back(center - armB);
    second.FPoints.push_back(center + armB);

    lines.push_back(std::move(first));
    lines.push_back(std::move(second));
}

void AddApsisMarkers(std::vector<TrajectoryPolyline>& lines, const KeplerPropagatorState& state, const dvec3& parentPos, const RocketTrajectoryDrawConfig& config)
{
    const double periapsisRadius = state.FSemiMajor * (1.0 - state.FEccentricity);
    if (periapsisRadius > 0.0)
    {
        const dvec3 periapsis = parentPos + state.FPeriapsisDirection * periapsisRadius;
        AddCross(lines, ToVec3(periapsis), state.FPeriapsisDirection, state.FMotionDirection, config.MarkerSize(), config.PeriapsisColorPacked());
    }

    if (state.FOrbitalEnergy < 0.0)
    {
        const double apoapsisRadius = state.FSemiMajor * (1.0 + state.FEccentricity);
        const dvec3 apoapsis = parentPos - state.FPeriapsisDirection * apoapsisRadius;
        AddCross(lines, ToVec3(apoapsis), state.FPeriapsisDirection, state.FMotionDirection, config.MarkerSize(), config.ApoapsisColorPacked());
    }
}

void PushLine(std::vector<TrajectoryPolyline>& lines, TrajectoryPolyline& line)
{
    if (line.FPoints.size() >= 2)
        lines.push_back(std::move(line));
}

// Propagated coast. WorldPos follows the moving parent. RelativePos stays parent-centered so a drawn leg keeps its starting origin.
struct SampleCursor
{
    KeplerPropagatorState State;
    EntityId Parent;
    dvec3 LegOrigin = dvec3(0.0);
    dvec3 WorldPos = dvec3(0.0);
    dvec3 WorldVel = dvec3(0.0);
    dvec3 RelativePos = dvec3(0.0);
    double Time = 0.0;
    double LegEnd = 0.0;
    u32 StepsLeft = 0;
    u32 Leg = 0;
    bool bCloseLeg = false;
};

bool IntegrateStep(SampleCursor& cursor, const BodyPredictor& predictor, double dt)
{
    dvec3 relativePos;
    dvec3 relativeVel;
    if (!KeplerPropagator::Advance(cursor.State, dt, relativePos, relativeVel))
        return false;

    cursor.Time += dt;
    if (cursor.StepsLeft > 0)
        cursor.StepsLeft--;

    dvec3 stepParentPos;
    dvec3 stepParentVel;
    if (!predictor.Predict(cursor.Parent, cursor.Time, stepParentPos, stepParentVel))
        return false;

    cursor.RelativePos = relativePos;
    cursor.WorldPos = stepParentPos + relativePos;
    cursor.WorldVel = stepParentVel + relativeVel;
    return true;
}

// Leave this sphere of influence, or enter a child, and recapture there. outSwitched is set when the new leg is ready.
bool RecaptureIfNeeded(SampleCursor& cursor,
      const BodyPredictor& predictor,
      ModuleAccessor<PlanetGravityModule>& gravityAccessor,
      float hyperbolaTimeCap,
      u32 sampleCount,
      bool& outSwitched)
{
    outSwitched = false;
    const EntityId nextParent = predictor.NextParent(cursor.Parent, cursor.WorldPos, cursor.Time);
    if (nextParent == cursor.Parent)
        return true;

    cursor.Leg++;
    if (cursor.Leg >= MaxLegs)
        return false;

    dvec3 nextPos;
    dvec3 nextVel;
    if (!predictor.Predict(nextParent, cursor.Time, nextPos, nextVel))
        return false;

    const PlanetGravityModule* nextGravity = gravityAccessor[nextParent];
    if (nextGravity == nullptr)
        return false;

    if (!KeplerPropagator::TryCapture(cursor.State, nextPos, nextVel, cursor.WorldPos, cursor.WorldVel, nextGravity->PlanetGravityConstant()))
        return false;

    const double duration = LegDuration(cursor.State, hyperbolaTimeCap);
    if (duration <= 0.0)
        return false;

    cursor.Parent = nextParent;
    cursor.LegOrigin = nextPos;
    cursor.LegEnd = cursor.Time + duration;
    cursor.StepsLeft = sampleCount;
    cursor.bCloseLeg = cursor.State.FOrbitalEnergy < 0.0;
    outSwitched = true;
    return true;
}

// Walk `cursor` to `targetTime` on the same sample grid as the drawn coast, then take a short step so the state lands on that time.
bool AdvanceToTime(SampleCursor& cursor,
      double targetTime,
      const BodyPredictor& predictor,
      ModuleAccessor<PlanetGravityModule>& gravityAccessor,
      float hyperbolaTimeCap,
      u32 sampleCount)
{
    SCOPED_PROFILE(Trajectory_AdvanceToTime);

    if (targetTime < cursor.Time)
        return false;

    while (cursor.Time < targetTime - 1e-8 && cursor.Leg < MaxLegs)
    {
        if (cursor.StepsLeft == 0)
            return false;

        double dt = (cursor.LegEnd - cursor.Time) / (double)cursor.StepsLeft;
        if (dt <= 1e-8)
            return false;

        if (cursor.Time + dt > targetTime)
            dt = targetTime - cursor.Time;

        if (!IntegrateStep(cursor, predictor, dt))
            return false;

        bool bSwitched = false;
        // A switch that does not fit in the leg budget still leaves a valid state when this step is the node itself.
        if (!RecaptureIfNeeded(cursor, predictor, gravityAccessor, hyperbolaTimeCap, sampleCount, bSwitched))
            return cursor.Time >= targetTime - 1e-6;
        (void)bSwitched;
    }

    return cursor.Time >= targetTime - 1e-6;
}

// Sample forward from `cursor`. Leg colors draw the coast. A fixed color with bDashed draws the post-burn prediction.
void SampleTrajectory(std::vector<TrajectoryPolyline>& lines,
      SampleCursor cursor,
      const BodyPredictor& predictor,
      ModuleAccessor<PlanetGravityModule>& gravityAccessor,
      ModuleAccessor<OrbitalPathFollowerModule>& followerAccessor,
      const RocketTrajectoryDrawConfig& config,
      u32 sampleCount,
      u32 color,
      bool bLegColors,
      bool bDashed)
{
    auto LegColor = [&](u32 leg) -> u32
    {
        if (bLegColors)
            return config.LegColorPacked(leg);
        return color;
    };

    TrajectoryPolyline line;
    line.FColor = LegColor(cursor.Leg);
    line.FbClosed = false;
    line.FbDashed = bDashed;
    line.FParentId = cursor.Parent;
    line.FLegOrigin = ToVec3(cursor.LegOrigin);
    line.FPoints.push_back(ToVec3(cursor.WorldPos));
    line.FTimes.push_back(cursor.Time);

    TrajectoryPolyline currentFrameLine;
    dvec3 currentFrameOrigin = dvec3(0.0);
    bool bCurrentFrameLine = false;

    auto FinishLeg = [&]()
    {
        const bool bClosed = line.FbClosed;
        PushLine(lines, line);
        if (bCurrentFrameLine)
        {
            currentFrameLine.FbClosed = bClosed;
            currentFrameLine.FbDashed = bDashed;
            PushLine(lines, currentFrameLine);
            bCurrentFrameLine = false;
        }
    };

    // A moving parent is also drawn where it is now. The coast's first leg already starts there, so a leg origin that matches the current position stays a single line.
    auto StartCurrentFrameLine = [&]()
    {
        bCurrentFrameLine = false;
        const OrbitalPathFollowerModule* legFollower = followerAccessor[cursor.Parent];
        if (legFollower == nullptr || !legFollower->Initialized())
            return;

        dvec3 parentNow;
        dvec3 parentVelocityNow;
        if (!predictor.Predict(cursor.Parent, 0.0, parentNow, parentVelocityNow))
            return;

        if (LengthSq(parentNow - cursor.LegOrigin) < 1.0)
            return;

        currentFrameOrigin = parentNow;
        currentFrameLine = TrajectoryPolyline{ };
        currentFrameLine.FColor = line.FColor;
        currentFrameLine.FbClosed = false;
        currentFrameLine.FbDashed = bDashed;
        currentFrameLine.FParentId = cursor.Parent;
        currentFrameLine.FLegOrigin = ToVec3(currentFrameOrigin);
        currentFrameLine.FPoints.push_back(ToVec3(parentNow + (cursor.WorldPos - cursor.LegOrigin)));
        currentFrameLine.FTimes.push_back(cursor.Time);
        bCurrentFrameLine = true;
    };

    StartCurrentFrameLine();

    while (cursor.Leg < MaxLegs)
    {
        if (cursor.StepsLeft == 0)
        {
            line.FbClosed = cursor.bCloseLeg;
            FinishLeg();
            break;
        }

        const double dt = (cursor.LegEnd - cursor.Time) / (double)cursor.StepsLeft;
        if (dt <= 1e-8)
        {
            line.FbClosed = cursor.bCloseLeg;
            FinishLeg();
            break;
        }

        if (!IntegrateStep(cursor, predictor, dt))
        {
            FinishLeg();
            break;
        }

        line.FPoints.push_back(ToVec3(cursor.LegOrigin + cursor.RelativePos));
        line.FTimes.push_back(cursor.Time);
        if (bCurrentFrameLine)
        {
            currentFrameLine.FPoints.push_back(ToVec3(currentFrameOrigin + cursor.RelativePos));
            currentFrameLine.FTimes.push_back(cursor.Time);
        }

        bool bSwitched = false;
        if (!RecaptureIfNeeded(cursor, predictor, gravityAccessor, config.HyperbolaTimeCap(), sampleCount, bSwitched))
        {
            line.FbClosed = false;
            FinishLeg();
            break;
        }

        if (!bSwitched)
            continue;

        line.FbClosed = false;
        FinishLeg();

        line = TrajectoryPolyline{ };
        line.FColor = LegColor(cursor.Leg);
        line.FbClosed = false;
        line.FbDashed = bDashed;
        line.FParentId = cursor.Parent;
        line.FLegOrigin = ToVec3(cursor.LegOrigin);
        line.FPoints.push_back(ToVec3(cursor.WorldPos));
        line.FTimes.push_back(cursor.Time);
        StartCurrentFrameLine();
    }
}
} // namespace

bool FindCoastPosition(const std::vector<TrajectoryPolyline>& polylines, double time, vec3& outPosition, vec3* outVelocity, EntityId* outParent, vec3* outLegOrigin)
{
    if (time < 0.0)
        return false;

    for (const TrajectoryPolyline& line : polylines)
    {
        const u32 count = (u32)line.FPoints.size();
        // Dashed lines are the post-burn prediction. Their times restart at the node, so the sample stays on the solid coast.
        if (count < 2 || line.FTimes.size() != count || line.FbDashed || !line.FParentId.Valid())
            continue;

        for (u32 index = 0; index + 1u < count; ++index)
        {
            const double startTime = line.FTimes[index];
            const double endTime = line.FTimes[index + 1u];
            if (time < startTime || time > endTime)
                continue;

            const double span = endTime - startTime;
            const float blend = (span <= 1e-8) ? 0.f : (float)((time - startTime) / span);
            outPosition = line.FPoints[index] * (1.f - blend) + line.FPoints[index + 1u] * blend;
            if (outVelocity != nullptr)
            {
                *outVelocity = (span <= 1e-8) ? vec3(0.f) : (line.FPoints[index + 1u] - line.FPoints[index]) * (float)(1.0 / span);
            }
            if (outParent != nullptr)
                *outParent = line.FParentId;
            if (outLegOrigin != nullptr)
                *outLegOrigin = line.FLegOrigin;
            return true;
        }
    }

    return false;
}

bool PredictCoastRelativeMotion(const RocketFlightPhaseSample& phase, double time, vec3& outRelativePosition, vec3& outRelativeVelocity)
{
    SCOPED_PROFILE(PredictCoastRelativeMotion);

    if (time < 0.0 || !phase.FVessel.FbValid || !phase.FbParentPoseValid || !phase.FOrbit.FbActive || !RocketTrajectoryDrawConfig::HasInstance())
        return false;

    const RocketTrajectoryDrawConfig& config = RocketTrajectoryDrawConfig::Instance();
    const u32 sampleCount = config.SampleCount();
    if (sampleCount < 2)
        return false;

    ModuleAccessor<RigidbodyModule> rigidbodyAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetaryBodySampledDataModule> bodySampleAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetGravityModule> gravityAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<OrbitalPathFollowerModule> followerAccessor(EEntityWorlds::STANDARD);

    BodyPredictor predictor{ rigidbodyAccessor, bodySampleAccessor, followerAccessor };

    const KeplerPropagatorState& state = phase.FOrbit;
    const dvec3 parentPos(phase.FParentPosition.x, phase.FParentPosition.y, phase.FParentPosition.z);
    const dvec3 rocketPosD(phase.FVessel.FPosition.x, phase.FVessel.FPosition.y, phase.FVessel.FPosition.z);
    const dvec3 rocketVelD(phase.FVessel.FVelocity.x, phase.FVessel.FVelocity.y, phase.FVessel.FVelocity.z);

    const double duration = LegDuration(state, config.HyperbolaTimeCap());
    if (duration <= 0.0)
        return false;

    SampleCursor cursor;
    cursor.State = state;
    cursor.Parent = phase.FParentId;
    cursor.LegOrigin = parentPos;
    cursor.WorldPos = rocketPosD;
    cursor.WorldVel = rocketVelD;
    cursor.Time = 0.0;
    cursor.LegEnd = duration;
    cursor.StepsLeft = sampleCount;
    cursor.Leg = 0;
    cursor.bCloseLeg = state.FOrbitalEnergy < 0.0;

    if (!AdvanceToTime(cursor, time, predictor, gravityAccessor, config.HyperbolaTimeCap(), sampleCount))
        return false;

    dvec3 nodeParentPos;
    dvec3 nodeParentVel;
    if (!predictor.Predict(cursor.Parent, cursor.Time, nodeParentPos, nodeParentVel))
        return false;

    outRelativePosition = ToVec3(cursor.WorldPos - nodeParentPos);
    outRelativeVelocity = ToVec3(cursor.WorldVel - nodeParentVel);
    return true;
}

RocketTrajectoryDrawerSystem::RocketTrajectoryDrawerSystem()
{
    RegisterDependency<PlayerControlledRocketModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RocketFlightSampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RigidbodyModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetaryBodySampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetGravityModule>(EEntityWorlds::STANDARD);
    RegisterDependency<OrbitalPathFollowerModule>(EEntityWorlds::STANDARD);
}

void RocketTrajectoryDrawerSystem::Submit() const
{
    if (!FbVisible)
        return;

    SubmitTrajectoryPolylines(FPolylines);
}

void RocketTrajectoryDrawerSystem::VirtualUpdate()
{
    ModuleSystem::VirtualUpdate();

    if (!FbVisible)
    {
        FPolylines.clear();
        FBuiltFrame = 0;
        return;
    }

    Build();
    FBuiltFrame = TimeManager::GetFrameNumber();
}

bool RocketTrajectoryDrawerSystem::BuiltOnPreviousFrame() const
{
    const u32 frame = TimeManager::GetFrameNumber();
    return FBuiltFrame != 0 && frame == FBuiltFrame + 1u;
}

void RocketTrajectoryDrawerSystem::Build()
{
    MemoryCategoryScope scope(MemoryCategory::Trajectory);
    SCOPED_PROFILE(RocketTrajectory_Build);

    FPolylines.clear();
    if (!RocketTrajectoryDrawConfig::HasInstance())
        return;

    const RocketTrajectoryDrawConfig& config = RocketTrajectoryDrawConfig::Instance();
    const u32 sampleCount = config.SampleCount();
    if (sampleCount < 2)
        return;

    ModuleAccessor<PlayerControlledRocketModule> playerControlledRocketAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketFlightSampledDataModule> sampleAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodyAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetaryBodySampledDataModule> bodySampleAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetGravityModule> gravityAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<OrbitalPathFollowerModule> followerAccessor(EEntityWorlds::STANDARD);

    AssertRelease(playerControlledRocketAccessor.size() <= 1);
    if (playerControlledRocketAccessor.size() == 0)
        return;

    PlayerControlledRocketModule& controlledRocket = *playerControlledRocketAccessor.begin();
    const RocketFlightSampledDataModule* sample = sampleAccessor[controlledRocket.ControlledRocket()];
    AssertRelease(sample != nullptr);
    const RocketFlightPhaseSample& phase = sample->PostPhysics();
    if (!phase.FVessel.FbValid || !phase.FbParentPoseValid || !phase.FOrbit.FbActive)
        return;

    BodyPredictor predictor{ rigidbodyAccessor, bodySampleAccessor, followerAccessor };

    const KeplerPropagatorState& state = phase.FOrbit;
    const dvec3 parentPos(phase.FParentPosition.x, phase.FParentPosition.y, phase.FParentPosition.z);
    const dvec3 rocketPosD(phase.FVessel.FPosition.x, phase.FVessel.FPosition.y, phase.FVessel.FPosition.z);
    const dvec3 rocketVelD(phase.FVessel.FVelocity.x, phase.FVessel.FVelocity.y, phase.FVessel.FVelocity.z);

    AddApsisMarkers(FPolylines, state, parentPos, config);

    double duration = LegDuration(state, config.HyperbolaTimeCap());
    if (duration <= 0.0)
        return;

    SampleCursor cursor;
    cursor.State = state;
    cursor.Parent = phase.FParentId;
    cursor.LegOrigin = parentPos;
    cursor.WorldPos = rocketPosD;
    cursor.WorldVel = rocketVelD;
    cursor.Time = 0.0;
    cursor.LegEnd = duration;
    cursor.StepsLeft = sampleCount;
    cursor.Leg = 0;
    cursor.bCloseLeg = state.FOrbitalEnergy < 0.0;

    // Burn-free coast. It stays the click target and is not cut where the node sits.
    {
        SCOPED_PROFILE(RocketTrajectory_SampleCoast);
        SampleTrajectory(FPolylines, cursor, predictor, gravityAccessor, followerAccessor, config, sampleCount, 0u, true, false);
    }

    // Second propagator. Walk the same coast to the node, turn the prograde/normal/radial burn into a world delta-v, and sample that orbit.
    const ManeuverNode& node = controlledRocket.GetManeuverNode();
    if (!node.Active() || node.TimeToNode() < 0.0)
        return;

    SampleCursor burnCursor = cursor;
    if (!AdvanceToTime(burnCursor, node.TimeToNode(), predictor, gravityAccessor, config.HyperbolaTimeCap(), sampleCount))
        return;

    dvec3 burnParentPos;
    dvec3 burnParentVel;
    if (!predictor.Predict(burnCursor.Parent, burnCursor.Time, burnParentPos, burnParentVel))
        return;

    vec3 burnWorld;
    if (!ManeuverNodeHelpers::ManeuverBurnWorldDeltaV(ToVec3(burnCursor.WorldPos - burnParentPos), ToVec3(burnCursor.WorldVel - burnParentVel), node.BurnCommand(), burnWorld))
        return;

    burnCursor.WorldVel += dvec3((double)burnWorld.x, (double)burnWorld.y, (double)burnWorld.z);

    const PlanetGravityModule* burnGravity = gravityAccessor[burnCursor.Parent];
    if (burnGravity == nullptr)
        return;

    if (!KeplerPropagator::TryCapture(burnCursor.State, burnParentPos, burnParentVel, burnCursor.WorldPos, burnCursor.WorldVel, burnGravity->PlanetGravityConstant()))
        return;

    const double burnLeg = LegDuration(burnCursor.State, config.HyperbolaTimeCap());
    if (burnLeg <= 0.0)
        return;

    burnCursor.LegOrigin = burnParentPos;
    burnCursor.LegEnd = burnCursor.Time + burnLeg;
    burnCursor.StepsLeft = sampleCount;
    burnCursor.Leg = 0;
    burnCursor.bCloseLeg = burnCursor.State.FOrbitalEnergy < 0.0;

    {
        SCOPED_PROFILE(RocketTrajectory_SamplePostBurn);
        SampleTrajectory(FPolylines, burnCursor, predictor, gravityAccessor, followerAccessor, config, sampleCount, config.PostBurnColorPacked(), false, true);
    }
}
} // namespace ECSEngine
