#include "stdafx.h"

#include "RocketTrajectoryDrawerSystem.h"

#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "KeplerPropagator.h"
#include "OrbitalPathFollowerModule.h"
#include "Physics/PhysicsAPI.h"
#include "PlanetGravityModule.h"
#include "PlanetarySOIManager.h"
#include "RocketManagerModule.h"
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

        const RigidbodyModule* body = FBodies[id];
        if (body == nullptr)
            return false;

        vec3 position;
        vec3 velocity;
        if (!Physics::GetBodyCenterOfMass(body->BodyHandle(), position))
            return false;
        if (!Physics::GetBodyVelocity(body->BodyHandle(), velocity))
            return false;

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
} // namespace

RocketTrajectoryDrawerSystem::RocketTrajectoryDrawerSystem()
{
    RegisterDependency<RocketManagerModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RigidbodyModule>(EEntityWorlds::STANDARD);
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
        return;

    Build();
}

void RocketTrajectoryDrawerSystem::Build()
{
    FPolylines.clear();
    if (!RocketTrajectoryDrawConfig::HasInstance())
        return;

    const RocketTrajectoryDrawConfig& config = RocketTrajectoryDrawConfig::Instance();
    const u32 sampleCount = config.SampleCount();
    if (sampleCount < 2)
        return;

    ModuleAccessor<RocketManagerModule> rocketAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodyAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetGravityModule> gravityAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<OrbitalPathFollowerModule> followerAccessor(EEntityWorlds::STANDARD);

    AssertRelease(rocketAccessor.size() <= 1);
    if (rocketAccessor.size() == 0)
        return;

    RocketManagerModule& rocket = *rocketAccessor.begin();
    const EntityId parentId = rocket.CurrentGravityTarget();
    if (!parentId.Valid())
        return;

    vec3 rocketPos;
    vec3 rocketVel;
    if (!rocket.ComputeActiveCenterOfMass(rigidbodyAccessor, rocketPos, &rocketVel))
        return;

    BodyPredictor predictor{ rigidbodyAccessor, followerAccessor };

    dvec3 parentPos;
    dvec3 parentVel;
    if (!predictor.Predict(parentId, 0.0, parentPos, parentVel))
        return;

    const PlanetGravityModule* gravity = gravityAccessor[parentId];
    if (gravity == nullptr)
        return;

    const dvec3 rocketPosD(rocketPos.x, rocketPos.y, rocketPos.z);
    const dvec3 rocketVelD(rocketVel.x, rocketVel.y, rocketVel.z);

    KeplerPropagatorState state;
    if (!KeplerPropagator::TryCapture(state, parentPos, parentVel, rocketPosD, rocketVelD, gravity->PlanetGravityConstant()))
        return;

    AddApsisMarkers(FPolylines, state, parentPos, config);

    double duration = LegDuration(state, config.HyperbolaTimeCap());
    if (duration <= 0.0)
        return;

    TrajectoryPolyline line;
    line.FColor = config.LegColorPacked(0);
    line.FbClosed = false;
    line.FPoints.push_back(rocketPos);
    line.FTimes.push_back(0.0);

    EntityId parent = parentId;
    double time = 0.0;
    double legEnd = duration;
    u32 stepsLeft = sampleCount;
    bool bCloseLeg = state.FOrbitalEnergy < 0.0;
    u32 leg = 0;
    dvec3 legOrigin = parentPos;
    TrajectoryPolyline currentFrameLine;
    dvec3 currentFrameOrigin;
    bool bCurrentFrameLine = false;

    auto FinishLeg = [&]()
    {
        PushLine(FPolylines, line);
        if (bCurrentFrameLine)
        {
            currentFrameLine.FbClosed = line.FbClosed;
            PushLine(FPolylines, currentFrameLine);
            bCurrentFrameLine = false;
        }
    };

    while (leg < MaxLegs)
    {
        if (stepsLeft == 0)
        {
            line.FbClosed = bCloseLeg;
            FinishLeg();
            break;
        }

        const double dt = (legEnd - time) / (double)stepsLeft;
        if (dt <= 1e-8)
        {
            line.FbClosed = bCloseLeg;
            FinishLeg();
            break;
        }

        dvec3 relativePos;
        dvec3 relativeVel;
        if (!KeplerPropagator::Advance(state, dt, relativePos, relativeVel))
        {
            FinishLeg();
            break;
        }

        time += dt;
        stepsLeft--;

        dvec3 stepParentPos;
        dvec3 stepParentVel;
        if (!predictor.Predict(parent, time, stepParentPos, stepParentVel))
        {
            FinishLeg();
            break;
        }

        const dvec3 worldPos = stepParentPos + relativePos;
        const dvec3 worldVel = stepParentVel + relativeVel;
        line.FPoints.push_back(ToVec3(legOrigin + relativePos));
        line.FTimes.push_back(time);
        if (bCurrentFrameLine)
        {
            currentFrameLine.FPoints.push_back(ToVec3(currentFrameOrigin + relativePos));
            currentFrameLine.FTimes.push_back(time);
        }

        const EntityId nextParent = predictor.NextParent(parent, worldPos, time);
        if (nextParent == parent)
            continue;

        line.FbClosed = false;
        FinishLeg();

        leg++;
        if (leg >= MaxLegs)
            break;

        dvec3 nextPos;
        dvec3 nextVel;
        if (!predictor.Predict(nextParent, time, nextPos, nextVel))
            break;

        const PlanetGravityModule* nextGravity = gravityAccessor[nextParent];
        if (nextGravity == nullptr)
            break;

        if (!KeplerPropagator::TryCapture(state, nextPos, nextVel, worldPos, worldVel, nextGravity->PlanetGravityConstant()))
            break;

        duration = LegDuration(state, config.HyperbolaTimeCap());
        if (duration <= 0.0)
            break;

        parent = nextParent;
        legOrigin = nextPos;
        legEnd = time + duration;
        stepsLeft = sampleCount;
        bCloseLeg = state.FOrbitalEnergy < 0.0;

        line = TrajectoryPolyline{};
        line.FColor = config.LegColorPacked(leg);
        line.FPoints.push_back(ToVec3(worldPos));
        line.FTimes.push_back(time);

        const OrbitalPathFollowerModule* legFollower = followerAccessor[parent];
        dvec3 parentNow;
        dvec3 parentVelocityNow;
        if (parent != parentId && legFollower != nullptr && legFollower->Initialized() && predictor.Predict(parent, 0.0, parentNow, parentVelocityNow))
        {
            currentFrameOrigin = parentNow;
            currentFrameLine = TrajectoryPolyline{};
            currentFrameLine.FColor = line.FColor;
            currentFrameLine.FbClosed = false;
            currentFrameLine.FPoints.push_back(ToVec3(parentNow + (worldPos - legOrigin)));
            currentFrameLine.FTimes.push_back(time);
            bCurrentFrameLine = true;
        }
    }
}
} // namespace ECSEngine
