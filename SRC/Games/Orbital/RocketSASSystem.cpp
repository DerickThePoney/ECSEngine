#include "stdafx.h"

#include "RocketSASSystem.h"

#include "Common/TimeManager.h"
#include "ECSCore/AdjustableDebugParameters.h"
#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "ManeuverNodeHelpers.h"
#include "OrbitalPathFollowerModule.h"
#include "Physics/PhysicsAPI.h"
#include "PlanetGravityModule.h"
#include "PlanetaryBodySampledDataModule.h"
#include "PlayerControlledRocketModule.h"
#include "RocketFlightSampledDataModule.h"
#include "RocketManagerModule.h"
#include "RocketTrajectoryDrawerSystem.h"

#include <cmath>

namespace ECSEngine
{
namespace SASHelpers
{
// Point the body +Y axis at noseDirection with the smallest rotation from `reference`
// (preserves roll / avoids the scenic SO(3) path when only pointing matters).
quat OrientationAlignNose(const vec3& noseDirection, const quat& reference)
{
    const vec3 desired = Normalize(noseDirection);
    const vec3 current = Normalize((mat4(reference) * vec4(0.f, 1.f, 0.f, 0.f)).xyz());
    const float d = Clamp(Dot(current, desired), -1.f, 1.f);
    if (d > 0.999999f)
        return reference;

    vec3 axis;
    float angle;
    if (d < -0.999999f)
    {
        axis = Normalize((mat4(reference) * vec4(1.f, 0.f, 0.f, 0.f)).xyz());
        angle = Pi();
    }
    else
    {
        axis = Normalize(Cross(current, desired));
        angle = acosf(d);
    }
    return quat(axis, angle) * reference;
}

void ComputeSASTarget(PlayerControlledRocketModule& controlledRocket, const RocketFlightPhaseSample& phase, const RocketTrajectoryDrawerSystem* drawer)
{
    if (controlledRocket.SASMode() == ESASMode::STABILITY)
    {
        if (controlledRocket.HasSASTarget())
            return;

        controlledRocket.SetSASTarget(phase.FRootOrientation);
        return;
    }

    if (!phase.FVessel.FbValid || !phase.FbParentPoseValid)
        return;

    vec3 rocketVelocity = phase.FVessel.FVelocity - phase.FParentVelocity;
    const vec3 radialOut = phase.FVessel.FPosition - phase.FParentPosition;
    const vec3 orbitNormal = Cross(radialOut, rocketVelocity);
    if (LengthSq(radialOut) < 1.e-4f)
        return;

    vec3 TargetDirection;
    switch (controlledRocket.SASMode())
    {
    case ESASMode::PROGRADE:
        if (LengthSq(rocketVelocity) < 0.25f)
            return;
        TargetDirection = rocketVelocity;
        break;
    case ESASMode::RETROGRADE:
        if (LengthSq(rocketVelocity) < 0.25f)
            return;
        TargetDirection = Invert(rocketVelocity);
        break;
    case ESASMode::RADIALOUT:
        TargetDirection = radialOut;
        break;
    case ESASMode::RADIALIN:
        TargetDirection = Invert(radialOut);
        break;
    case ESASMode::NORMAL:
        if (LengthSq(orbitNormal) < 1.e-4f)
            return;
        TargetDirection = orbitNormal;
        break;
    case ESASMode::ANTINORMAL:
        if (LengthSq(orbitNormal) < 1.e-4f)
            return;
        TargetDirection = Invert(orbitNormal);
        break;
    case ESASMode::MANEUVER_TARGET:
    {
        // BurnCommand is prograde, normal, and radial at the node. An inactive node, or a frame that cannot be built, keeps the previous target.
        const ManeuverNode& node = controlledRocket.GetManeuverNode();
        if (!node.Active() || node.TimeToNode() < 0.0)
            return;

        vec3 relativePosition;
        vec3 relativeVelocity;
        bool bHaveCoast = false;
        // The drawer builds after this update, so a hit is the coast from the previous frame.
        if (drawer != nullptr && drawer->BuiltOnPreviousFrame())
        {
            vec3 coastPosition;
            vec3 coastVelocity;
            vec3 legOrigin;
            if (FindCoastPosition(drawer->Polylines(), node.TimeToNode(), coastPosition, &coastVelocity, nullptr, &legOrigin))
            {
                relativePosition = coastPosition - legOrigin;
                relativeVelocity = coastVelocity;
                bHaveCoast = true;
            }
        }

        vec3 burnWorld;
        if (!bHaveCoast || !ManeuverNodeHelpers::ManeuverBurnWorldDeltaV(relativePosition, relativeVelocity, node.BurnCommand(), burnWorld))
        {
            if (!PredictCoastRelativeMotion(phase, node.TimeToNode(), relativePosition, relativeVelocity))
                return;
            if (!ManeuverNodeHelpers::ManeuverBurnWorldDeltaV(relativePosition, relativeVelocity, node.BurnCommand(), burnWorld))
                return;
        }

        TargetDirection = burnWorld;
        break;
    }
    default:
        return;
    }

    quat reference;
    if (controlledRocket.HasSASTarget())
        reference = controlledRocket.SASTarget();
    else
        reference = phase.FRootOrientation;

    controlledRocket.SetSASTarget(OrientationAlignNose(TargetDirection, reference));
}
} // namespace SASHelpers

RocketSASSystem::RocketSASSystem()
{
    RegisterDependency<PlayerControlledRocketModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RocketManagerModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RocketFlightSampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RigidbodyModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetGravityModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetaryBodySampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<OrbitalPathFollowerModule>(EEntityWorlds::STANDARD);
}

void RocketSASSystem::VirtualUpdate()
{
    ModuleSystem::VirtualUpdate();

    ModuleAccessor<PlayerControlledRocketModule> playerControlledRocketAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketManagerModule> rocketManagerAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketFlightSampledDataModule> sampleAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodyAccessor(EEntityWorlds::STANDARD);

    AssertRelease(playerControlledRocketAccessor.size() <= 1); // Pour l'instant on en prend qu'un !!

    const float DT = TimeManager::GameplayDeltaTime();
    foreachitem(controlledRocket, playerControlledRocketAccessor)
    {
        const RocketFlightSampledDataModule* sample = sampleAccessor[controlledRocket.ControlledRocket()];
        AssertRelease(sample != nullptr);
        const RocketFlightPhaseSample& phase = sample->PreForce();

        if (!controlledRocket.SASActivated())
            continue;

        SASHelpers::ComputeSASTarget(controlledRocket, phase, FTrajectoryDrawer);

        if (!controlledRocket.HasSASTarget())
            continue;

        ADJUSTABLE_DEBUG_PARAMETER_SINGLE(maxTorque, 300.f, "Max torque", "SAS", 15.f, 5000.f);
        ADJUSTABLE_DEBUG_PARAMETER_SINGLE(timeToTarget, 1.f, "Arrive time to target", "SAS", 0.1f, 5.f);
        ADJUSTABLE_DEBUG_PARAMETER_SINGLE(maxAngSpeed, 2.f, "Max ang speed", "SAS", 0.1f, 10.f);
        if (controlledRocket.SASMode() == ESASMode::STABILITY && controlledRocket.IsSteering() && phase.FbInertiaValid)
        {
            // Rotate the SAS target. A cancelled stick or a zero inertia would put a NaN in the hold.
            const vec3 TargetSteering = controlledRocket.TargetSteeringAngle();
            // The stick is a nozzle euler angle. That gimbal turns the nose toward (x, 0, -z).
            // Using (x, 0, z) as the rotation axis swung the hold 90 degrees: down moved the nose on +X.
            const vec3 Stick = (mat4(phase.FRootOrientation) * vec4(-TargetSteering.z, 0.f, -TargetSteering.x, 0.f)).xyz();
            if (LengthSq(Stick) > 1.e-8f)
            {
                const vec3 Axis = Normalize(Stick);
                const float stackInertia = Dot(Axis, phase.FInertiaWorld * Axis);
                if (stackInertia > 1.e-4f)
                {
                    const float steerRate = Min(maxAngSpeed, (maxTorque / stackInertia) * timeToTarget);
                    const quat delta(Axis, steerRate * DT);
                    controlledRocket.SetSASTarget(Normalize(delta * controlledRocket.SASTarget()));
                }
            }
        }

        // Steer towards target
        const RocketManagerModule* rocketManager = rocketManagerAccessor[controlledRocket.ControlledRocket()];
        AssertRelease(rocketManager != nullptr);

        const RigidbodyModule* rootBody = rigidbodyAccessor[rocketManager->RootId()];
        const quat qCurrent = phase.FRootOrientation;
        quat qError = controlledRocket.SASTarget() * Conjugate(qCurrent);

        if (qError.w < 0)
        {
            qError = Invert(qError);
        }

        vec3 Axis = vec3(qError.x, qError.y, qError.z);
        float Angle = Atan2(Length(Axis), qError.w) * 2;

        // Millington arrive-align: desiredω = min(maxAngSpeed, Angle/timeToTarget).
        // Near target this matches old PD (stiffness=gain/timeToTarget, damping=gain);
        // far away it cruises at maxAngSpeed instead of seeking harder with angle.
        ADJUSTABLE_DEBUG_PARAMETER_SINGLE(arriveGain, 80.f, "Arrive gain", "SAS", 15.f, 500.f);
        ADJUSTABLE_DEBUG_PARAMETER_SINGLE(targetRadius, 0.02f, "Arrive target radius", "SAS", 0.f, 0.2f);

        vec3 Omega;
        Physics::GetBodyRotationVelocity(rootBody->BodyHandle(), Omega);

        vec3 desiredOmega(0.f);
        const float ttt = Max(timeToTarget, 1.e-3f);
        vec3 errorAxis(0.f);
        if (LengthSq(Axis) > 1.e-8f && Angle > targetRadius)
        {
            errorAxis = Normalize(Axis);
            desiredOmega = errorAxis * Min(maxAngSpeed, Angle / ttt);
        }

        const vec3 rateError = desiredOmega - Omega;
        vec3 torque = arriveGain * rateError;
        if (Length(torque) > maxTorque)
            torque = Normalize(torque) * maxTorque;

        Physics::AddTorqueToBody(rootBody->BodyHandle(), torque);
    }
}
} // namespace ECSEngine