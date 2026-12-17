#include "stdafx.h"

#include "BallJointBatch.h"

#include "Island.h"
#include "JointBatchHelpers.h"
#include "PhysicsEngine.h"
#include "RigidBody.h"

namespace ECSEngine
{
namespace Physics
{

IMPLEMENT_POOL_ALLOCATED(BallJointState, MemoryCategory::Physics);

void BallJointBatch::Initialize(Island* /*island*/)
{
    FStates.clear();
    FStates.reserve(FJoints.size());

    PhysicsEngine& Engine = PhysicsEngine::Instance();
    foreachitem(J, FJoints)
    {
        RigidBody* bodyA = Engine.GetRigidBody(J->FBodyA);
        RigidBody* bodyB = Engine.GetRigidBody(J->FBodyB);
        AssertRelease(bodyA && bodyB);

        BallJointState& S = FStates.emplace_back();
        S.Joint = J;
        S.IndexA = bodyA->FIslandIndex;
        S.IndexB = bodyB->FIslandIndex;
        S.MA = bodyA->FInvMass;
        S.MB = bodyB->FInvMass;
        S.IA = bodyA->FInverseInertiaTensorWorld;
        S.IB = bodyB->FInverseInertiaTensorWorld;
        S.PointImpulse = J->FPointImpulse;
        S.MotorImpulse = J->FMotorImpulse;
        S.ConeLimitImpulse = J->FConeLimitImpulse;
    }
}

// Velocity prepare. The ball joint keeps the anchors together and leaves rotation free,
// except for an optional cone and an optional motor. The motor stays velocity-only so a gimbal can still steer.
// The cone is also corrected in SolvePosition, because this velocity pass does not write an angle back.
void BallJointBatch::PreSolve(Island* island, float dt)
{
    PhysicsEngine& Engine = PhysicsEngine::Instance();
    foreachitem(S, FStates)
    {
        BallJoint* J = S.Joint;
        RigidBody* bodyA = Engine.GetRigidBody(J->FBodyA);
        RigidBody* bodyB = Engine.GetRigidBody(J->FBodyB);
        AssertRelease(bodyA && bodyB);

        vec3& vA = island->FVelocities[S.IndexA].FLinearVelocity;
        vec3& wA = island->FVelocities[S.IndexA].FRotationVelocity;
        vec3& vB = island->FVelocities[S.IndexB].FLinearVelocity;
        vec3& wB = island->FVelocities[S.IndexB].FRotationVelocity;

        // World anchors, and the same points relative to each center of mass. C = xB - xA.
        S.xA = (bodyA->GetTransform() * vec4::MakeHomogeneousPositionVec4(J->FConfig.FCommon.FAnchorALocal)).xyz();
        S.xB = (bodyB->GetTransform() * vec4::MakeHomogeneousPositionVec4(J->FConfig.FCommon.FAnchorBLocal)).xyz();
        S.rA = S.xA - bodyA->FCenterOfMassWorld;
        S.rB = S.xB - bodyB->FCenterOfMassWorld;
        S.C = S.xB - S.xA;

        ComputeJointConstraintForI(S.M_eff.x, S.bias.x, vec3(1.f, 0.f, 0.f), S.C.x, S.MA, S.MB, S.IA, S.IB, S.rA, S.rB, dt);
        ComputeJointConstraintForI(S.M_eff.y, S.bias.y, vec3(0.f, 1.f, 0.f), S.C.y, S.MA, S.MB, S.IA, S.IB, S.rA, S.rB, dt);
        ComputeJointConstraintForI(S.M_eff.z, S.bias.z, vec3(0.f, 0.f, 1.f), S.C.z, S.MA, S.MB, S.IA, S.IB, S.rA, S.rB, dt);

        // Warm start. Reapplying last frame's impulse keeps the stack from sagging for one step.
        {
            const vec3 P = S.PointImpulse;
            vA -= P * S.MA;
            wA -= S.IA * Cross(S.rA, P);
            vB += P * S.MB;
            wB += S.IB * Cross(S.rB, P);
        }

        const mat4 TA = bodyA->GetTransform();
        const mat4 TB = bodyB->GetTransform();

        S.coneLimitActive = false;
        S.coneM_eff = 0.f;
        S.coneBias = 0.f;
        S.coneAxis = vec3();
        S.coneAngle = 0.f;

        // Cone: once the angle between the two axes passes the limit, a torque about coneAxis pulls it back.
        // The axis is - (aA × aB), so a positive impulse reduces the angle. Inside the cone the impulse is cleared.
        if (J->FConfig.FEnableConeLimit)
        {
            const vec3 aA = Normalize((TA * vec4::MakeHomogeneousDirectionVec4(J->FAxisALocal)).xyz());
            const vec3 aB = Normalize((TB * vec4::MakeHomogeneousDirectionVec4(J->FAxisBLocal)).xyz());
            const float cosTheta = Clamp(Dot(aA, aB), -1.f, 1.f);
            S.coneAngle = acosf(cosTheta);

            if (S.coneAngle > J->FConfig.FMaxConeAngle - JOINT_ANGULAR_SLOP)
            {
                vec3 u = Cross(aA, aB);
                const float uLen = Length(u);
                if (uLen > 1e-4f)
                {
                    u *= 1.f / uLen;
                    S.coneAxis = Invert(u);
                    S.coneLimitActive = true;

                    const float C = S.coneAngle - J->FConfig.FMaxConeAngle;
                    const float K = Dot(S.coneAxis, S.IA * S.coneAxis) + Dot(S.coneAxis, S.IB * S.coneAxis);
                    S.coneM_eff = (fabsf(K) < 1e-3f) ? 0.f : 1.f / K;
                    S.coneBias = (C < JOINT_ANGULAR_SLOP) ? 0.f : -(JOINT_BAUMGARTE / dt) * C;
                }
                else
                {
                    S.ConeLimitImpulse = 0.f;
                }
            }
            else
            {
                S.ConeLimitImpulse = 0.f;
            }
        }

        S.motorM_eff = vec3();
        S.motorVelocityWorld = vec3();
        S.maxMotorImpulse = 0.f;

        // Motor, in A's frame. Target mode turns the orientation error into an angular velocity
        // (stiffness * rotation vector). Any component that would push further out through an active cone is removed.
        // The delivered impulse is clamped to FMaxMotorTorque * dt.
        if (J->FEnableMotor)
        {
            const mat4 RA = mat4(bodyA->FOrientation);
            S.e0 = Normalize((RA * vec4::MakeHomogeneousDirectionVec4(vec3(1, 0, 0))).xyz());
            S.e1 = Normalize((RA * vec4::MakeHomogeneousDirectionVec4(vec3(0, 1, 0))).xyz());
            S.e2 = Normalize((RA * vec4::MakeHomogeneousDirectionVec4(vec3(0, 0, 1))).xyz());

            vec3 motorVelLocal = J->FMotorVelocityLocal;
            if (J->FUseTargetOrientation)
            {
                const quat qRel = JointQuatConjugate(bodyA->FOrientation) * bodyB->FOrientation;
                const mat4 Rtarget = EulerAnglesXYZ(J->FTargetEulerAngles.x, J->FTargetEulerAngles.y, J->FTargetEulerAngles.z);
                const quat qTarget = quat::FromMat4(Rtarget);
                const quat qErr = JointQuatConjugate(qRel) * qTarget;
                motorVelLocal = JointQuatToRotVec(qErr, false) * J->FMotorStiffness;
            }

            S.motorVelocityWorld = S.e0 * motorVelLocal.x + S.e1 * motorVelLocal.y + S.e2 * motorVelLocal.z;

            if (S.coneLimitActive)
            {
                const vec3 u = Invert(S.coneAxis);
                const float outward = Dot(S.motorVelocityWorld, u);
                if (outward > 0.f)
                    S.motorVelocityWorld -= u * outward;
            }

            auto angularMeff = [&](const vec3& e) -> float
            {
                const float K = Dot(e, S.IA * e) + Dot(e, S.IB * e);
                return (fabsf(K) < 1e-3f) ? 0.f : 1.f / K;
            };
            S.motorM_eff.x = angularMeff(S.e0);
            S.motorM_eff.y = angularMeff(S.e1);
            S.motorM_eff.z = angularMeff(S.e2);
            S.maxMotorImpulse = J->FMaxMotorTorque * dt;

            const vec3 tau = S.e0 * S.MotorImpulse.x + S.e1 * S.MotorImpulse.y + S.e2 * S.MotorImpulse.z;
            wA -= S.IA * tau;
            wB += S.IB * tau;
        }
        else
        {
            S.MotorImpulse = vec3();
        }

        if (S.coneLimitActive)
        {
            const vec3 tau = S.coneAxis * S.ConeLimitImpulse;
            wA -= S.IA * tau;
            wB += S.IB * tau;
        }
    }
}

void BallJointBatch::SolveVelocity(Island* island)
{
    foreachitem(S, FStates)
    {
        vec3& vA = island->FVelocities[S.IndexA].FLinearVelocity;
        vec3& wA = island->FVelocities[S.IndexA].FRotationVelocity;
        vec3& vB = island->FVelocities[S.IndexB].FLinearVelocity;
        vec3& wB = island->FVelocities[S.IndexB].FRotationVelocity;

        // Anchor velocity, including the tangential speed from each body's spin.
        // All three axes read this one velocity, then the summed impulse is applied once.
        {
            const vec3 v_rel = (vB + Cross(wB, S.rB)) - (vA + Cross(wA, S.rA));
            vec3 P;
            ComputeJointImpulseForI(S.PointImpulse.x, P.x, v_rel.x, S.M_eff.x, S.bias.x);
            ComputeJointImpulseForI(S.PointImpulse.y, P.y, v_rel.y, S.M_eff.y, S.bias.y);
            ComputeJointImpulseForI(S.PointImpulse.z, P.z, v_rel.z, S.M_eff.z, S.bias.z);
            vA -= P * S.MA;
            wA -= S.IA * Cross(S.rA, P);
            vB += P * S.MB;
            wB += S.IB * Cross(S.rB, P);
        }

        if (S.Joint->FEnableMotor)
        {
            auto solveMotorAxis = [&](float& impulseI, float M_effi, const vec3& e)
            {
                if (M_effi <= 0.f)
                    return;
                const float targetW = Dot(e, S.motorVelocityWorld);
                const float Jv = Dot(e, wB - wA);
                float dLambda = -M_effi * (Jv - targetW);
                const float old = impulseI;
                impulseI = Clamp(old + dLambda, -S.maxMotorImpulse, S.maxMotorImpulse);
                dLambda = impulseI - old;
                const vec3 tau = e * dLambda;
                wA -= S.IA * tau;
                wB += S.IB * tau;
            };

            solveMotorAxis(S.MotorImpulse.x, S.motorM_eff.x, S.e0);
            solveMotorAxis(S.MotorImpulse.y, S.motorM_eff.y, S.e1);
            solveMotorAxis(S.MotorImpulse.z, S.motorM_eff.z, S.e2);
        }

        if (S.coneLimitActive && S.coneM_eff > 0.f)
        {
            const float Jv = Dot(S.coneAxis, wB - wA);
            float dLambda = -S.coneM_eff * (Jv + S.coneBias);
            const float old = S.ConeLimitImpulse;
            S.ConeLimitImpulse = Max(old + dLambda, 0.f);
            dLambda = S.ConeLimitImpulse - old;
            const vec3 tau = S.coneAxis * dLambda;
            wA -= S.IA * tau;
            wB += S.IB * tau;
        }
    }
}

// Anchors first, then the cone when the limit is enabled. The motor stays velocity-only so the gimbal can still steer.
// The cone used to be velocity-only too, and a fast step wrote an angle past FMaxConeAngle that nothing pulled back.
bool BallJointBatch::SolvePosition(Island* /*island*/)
{
    bool any = false;
    PhysicsEngine& Engine = PhysicsEngine::Instance();
    foreachitem(S, FStates)
    {
        BallJoint* J = S.Joint;
        RigidBody* bodyA = Engine.GetRigidBody(J->FBodyA);
        RigidBody* bodyB = Engine.GetRigidBody(J->FBodyB);
        AssertRelease(bodyA && bodyB);

        JointPositionBody A;
        JointPositionBody B;
        JointLoadPositionBody(A, bodyA->FCenterOfMassWorld, bodyA->FOrientation, bodyA->FInvMass, bodyA->FInverseInertiaTensor);
        JointLoadPositionBody(B, bodyB->FCenterOfMassWorld, bodyB->FOrientation, bodyB->FInvMass, bodyB->FInverseInertiaTensor);

        const vec3 rA = JointRotate(A.orientation, J->FConfig.FCommon.FAnchorALocal - bodyA->FCenterOfMassLocal);
        const vec3 rB = JointRotate(B.orientation, J->FConfig.FCommon.FAnchorBLocal - bodyB->FCenterOfMassLocal);
        const vec3 separation = (B.center + rB) - (A.center + rA);

        bool moved = ApplyJointPointSeparation(A, B, rA, rB, separation);
        if (J->FConfig.FEnableConeLimit)
            moved = ApplyBallConePosition(A, B, J->FAxisALocal, J->FAxisBLocal, J->FConfig.FMaxConeAngle) || moved;
        if (!moved)
            continue;

        any = true;
        JointStorePositionBody(bodyA->FPosition, bodyA->FCenterOfMassWorld, bodyA->FOrientation, bodyA->FCenterOfMassLocal, A);
        JointStorePositionBody(bodyB->FPosition, bodyB->FCenterOfMassWorld, bodyB->FOrientation, bodyB->FCenterOfMassLocal, B);
    }
    return any;
}

// Store the velocity impulses for next frame's warm start. Position corrections are not included.
void BallJointBatch::Shutdown()
{
    foreachitem(S, FStates)
    {
        S.Joint->FPointImpulse = S.PointImpulse;
        S.Joint->FMotorImpulse = S.MotorImpulse;
        S.Joint->FConeLimitImpulse = S.ConeLimitImpulse;
    }
}

} // namespace Physics
} // namespace ECSEngine
