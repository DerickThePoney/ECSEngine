#include "stdafx.h"

#include "JointBatchHelpers.h"

namespace ECSEngine
{
namespace Physics
{

namespace
{

// Portion of C that sits outside the slop, keeping C's sign. The position pass corrects this,
// so the error approaches the slop boundary from the outside and a resting joint does not hunt zero.
float JointAxisExcess(float C, float slop)
{
    const float magnitude = fabsf(C);
    if (magnitude <= slop)
        return 0.f;
    return copysignf(magnitude - slop, C);
}

// Position impulse along one axis. K is the relative-pose change per unit impulse.
// A linear axis includes both inverse masses and the inertia felt through the lever arm r × axis.
// An angular axis is a pure torque, so K is only the inertia of A and B about that axis.
// lambda = -baumgarte / K * excess. The minus sign is what closes a positive error.
float JointPositionLambda(const JointPositionBody& A, const JointPositionBody& B, const vec3& rA, const vec3& rB, const vec3& axis, float C, float slop, bool bAngular)
{
    const float excess = JointAxisExcess(C, slop);
    if (excess == 0.f)
        return 0.f;

    float K = 0.f;
    if (bAngular)
    {
        K = Dot(axis, A.invInertiaWorld * axis) + Dot(axis, B.invInertiaWorld * axis);
    }
    else
    {
        const vec3 rai = Cross(rA, axis);
        const vec3 rbi = Cross(rB, axis);
        K = A.invMass + B.invMass + Dot(rai, A.invInertiaWorld * rai) + Dot(rbi, B.invInertiaWorld * rbi);
    }

    if (fabsf(K) < 1.e-3f)
        return 0.f;
    return -JOINT_BAUMGARTE * (1.f / K) * excess;
}

void RefreshPositionInertia(JointPositionBody& body)
{
    body.invInertiaWorld = JointInvInertiaWorld(body.invInertiaLocal, body.orientation);
}

// A is pushed by -impulse and B by +impulse, which is the same split the velocity solver uses.
// A linear impulse applied away from the center of mass also rotates the body, by I^-1 * (r × P).
// World inertia is refreshed because the next axis is solved with the orientation this impulse just wrote.
void ApplyPositionImpulse(JointPositionBody& A, JointPositionBody& B, const vec3& rA, const vec3& rB, const vec3& linearImpulse, const vec3& torque)
{
    if (LengthSq(linearImpulse) > 0.f)
    {
        A.center -= linearImpulse * A.invMass;
        B.center += linearImpulse * B.invMass;

        const vec3 rotA = A.invInertiaWorld * Cross(rA, linearImpulse);
        const vec3 rotB = B.invInertiaWorld * Cross(rB, linearImpulse);
        if (LengthSq(rotA) > 0.f)
            A.orientation = Normalize(AddVectorToQuaternion(A.orientation, rotA * -1.f));
        if (LengthSq(rotB) > 0.f)
            B.orientation = Normalize(AddVectorToQuaternion(B.orientation, rotB));
    }

    if (LengthSq(torque) > 0.f)
    {
        const vec3 rotA = A.invInertiaWorld * torque;
        const vec3 rotB = B.invInertiaWorld * torque;
        if (LengthSq(rotA) > 0.f)
            A.orientation = Normalize(AddVectorToQuaternion(A.orientation, rotA * -1.f));
        if (LengthSq(rotB) > 0.f)
            B.orientation = Normalize(AddVectorToQuaternion(B.orientation, rotB));
    }

    RefreshPositionInertia(A);
    RefreshPositionInertia(B);
}

} // namespace

void ComputeJointConstraintForI(float& M_effi, float& biasi, vec3 ei, float Ci, float invMassA, float invMassB, const mat3& IA, const mat3& IB,
                                const vec3& rA, const vec3& rB, float parDT)
{
    const vec3 rai = Cross(rA, ei);
    const vec3 rbi = Cross(rB, ei);
    const float Ki = invMassA + invMassB + Dot(rai, IA * rai) + Dot(rbi, IB * rbi);
    M_effi = (abs(Ki) < 1.e-3f) ? 0.f : 1.f / Ki;
    biasi = (abs(Ci) < JOINT_LINEAR_SLOP) ? 0.f : (JOINT_BAUMGARTE / parDT) * Ci;
}

void ComputeJointImpulseForI(float& PointImpulseI, float& Pi, float v_reli, float M_effi, float biasi)
{
    const float dli = -M_effi * (v_reli + biasi);
    PointImpulseI += dli;
    Pi = dli;
}

float JointLimitBias(float signedC, float dt)
{
    return -0.1f * (JOINT_BAUMGARTE / dt) * fabsf(signedC);
}

mat3 JointInvInertiaWorld(const mat3& invInertiaLocal, const quat& orientation)
{
    const mat3 worldRotation = GetRotation(mat4(orientation));
    return worldRotation * invInertiaLocal * Transpose(worldRotation);
}

void JointLoadPositionBody(JointPositionBody& out, const vec3& center, const quat& orientation, float invMass, const mat3& invInertiaLocal)
{
    out.center = center;
    out.orientation = orientation;
    out.invMass = invMass;
    out.invInertiaLocal = invInertiaLocal;
    out.invInertiaWorld = JointInvInertiaWorld(invInertiaLocal, orientation);
}

void JointStorePositionBody(vec3& position, vec3& centerOfMassWorld, quat& orientation, const vec3& comLocal, const JointPositionBody& solved)
{
    // FPosition is the body origin, not the center of mass. Anchors are read from Translation(FPosition) * orientation.
    centerOfMassWorld = solved.center;
    orientation = solved.orientation;
    position = centerOfMassWorld - (mat4(orientation) * vec4::MakeHomogeneousPositionVec4(comLocal)).xyz();
}

vec3 JointRotate(const quat& orientation, const vec3& localVector)
{
    return (mat4(orientation) * vec4::MakeHomogeneousDirectionVec4(localVector)).xyz();
}

vec3 JointWeldAngularError(const quat& orientationA, const quat& orientationB, const quat& bindRelative)
{
    const quat qRel = JointQuatConjugate(orientationA) * orientationB;
    const quat qErr = JointQuatConjugate(bindRelative) * qRel;
    return JointQuatToRotVec(qErr);
}

float HingeAngle(const quat& orientationA, const quat& orientationB, const vec3& axisALocal, const vec3& refALocal, const vec3& refBLocal, float referenceAngle, float unwrapRef)
{
    const vec3 aA = Normalize(JointRotate(orientationA, axisALocal));
    const vec3 refA = JointRotate(orientationA, refALocal);
    const vec3 refB = JointRotate(orientationB, refBLocal);
    const float thetaRaw = atan2f(Dot(aA, Cross(refA, refB)), Dot(refA, refB));
    return JointUnwrapAngle(thetaRaw - referenceAngle, unwrapRef);
}

bool ApplyJointPositionAxis(JointPositionBody& A, JointPositionBody& B, const vec3& rA, const vec3& rB, const vec3& axis, float C, float slop, bool bAngular)
{
    const float lambda = JointPositionLambda(A, B, rA, rB, axis, C, slop, bAngular);
    if (lambda == 0.f)
        return false;

    if (bAngular)
        ApplyPositionImpulse(A, B, vec3(0.f), vec3(0.f), vec3(0.f), axis * lambda);
    else
        ApplyPositionImpulse(A, B, rA, rB, axis * lambda, vec3(0.f));
    return true;
}

bool ApplyJointPointSeparation(JointPositionBody& A, JointPositionBody& B, const vec3& rA, const vec3& rB, const vec3& separation)
{
    const vec3 axes[3] = { vec3(1.f, 0.f, 0.f), vec3(0.f, 1.f, 0.f), vec3(0.f, 0.f, 1.f) };
    const float components[3] = { separation.x, separation.y, separation.z };
    vec3 impulse(0.f);
    bool any = false;
    for (int i = 0; i < 3; ++i)
    {
        const float lambda = JointPositionLambda(A, B, rA, rB, axes[i], components[i], JOINT_LINEAR_SLOP, false);
        if (lambda != 0.f)
        {
            impulse += axes[i] * lambda;
            any = true;
        }
    }
    if (!any)
        return false;

    ApplyPositionImpulse(A, B, rA, rB, impulse, vec3(0.f));
    return true;
}

bool ApplyWeldAngularPosition(JointPositionBody& A, JointPositionBody& B, const quat& bindRelative)
{
    bool any = false;
    for (int i = 0; i < 3; ++i)
    {
        const vec3 angularC = JointWeldAngularError(A.orientation, B.orientation, bindRelative);
        const vec3 localAxes[3] = { vec3(1.f, 0.f, 0.f), vec3(0.f, 1.f, 0.f), vec3(0.f, 0.f, 1.f) };
        const float components[3] = { angularC.x, angularC.y, angularC.z };
        const vec3 axis = Normalize(JointRotate(A.orientation, localAxes[i]));
        const float C = components[i];
        if (ApplyJointPositionAxis(A, B, vec3(0.f), vec3(0.f), axis, C, JOINT_ANGULAR_SLOP, true))
            any = true;
    }
    return any;
}

bool ApplyHingeSwingPosition(JointPositionBody& A, JointPositionBody& B, const vec3& axisALocal, const vec3& axisBLocal)
{
    bool any = false;
    // t1, t2 span the plane perpendicular to aA. Dot(t, aB) is the swing error: zero when aB lies on aA.
    // u = aB × t is the torque axis that reduces that component. The second axis is rebuilt after the first
    // has rotated the bodies. Neither axis is aA, so the spin around the pin is not corrected here.
    for (int k = 0; k < 2; ++k)
    {
        const vec3 aA = Normalize(JointRotate(A.orientation, axisALocal));
        const vec3 aB = Normalize(JointRotate(B.orientation, axisBLocal));
        vec3 t1;
        vec3 t2;
        JointComputeBasis(aA, t1, t2);
        const vec3& t = (k == 0) ? t1 : t2;
        const vec3 u = Cross(aB, t);
        if (ApplyJointPositionAxis(A, B, vec3(0.f), vec3(0.f), u, Dot(t, aB), JOINT_ANGULAR_SLOP, true))
            any = true;
    }
    return any;
}

bool ApplyHingeStopPosition(JointPositionBody& A, JointPositionBody& B, const vec3& axisALocal, const vec3& refALocal, const vec3& refBLocal, float referenceAngle, float lower, float upper, float unwrapRef)
{
    const float theta = HingeAngle(A.orientation, B.orientation, axisALocal, refALocal, refBLocal, referenceAngle, unwrapRef);
    float C = 0.f;
    if (theta < lower - JOINT_ANGULAR_SLOP)
        C = theta - lower;
    else if (theta > upper + JOINT_ANGULAR_SLOP)
        C = theta - upper;
    else
        return false;

    // C = theta - stop, so it is negative below the lower stop and positive above the upper stop.
    // The torque is about +aA. A negative C rotates theta up, a positive C rotates it down.
    // The velocity stop flips the axis at the upper limit because its impulse is clamped to >= 0.
    // This pass is not clamped, so the sign of C is enough and the axis stays +aA.
    const vec3 aA = Normalize(JointRotate(A.orientation, axisALocal));
    return ApplyJointPositionAxis(A, B, vec3(0.f), vec3(0.f), aA, C, JOINT_ANGULAR_SLOP, true);
}

bool ApplyBallConePosition(JointPositionBody& A, JointPositionBody& B, const vec3& axisALocal, const vec3& axisBLocal, float maxCone)
{
    const vec3 aA = Normalize(JointRotate(A.orientation, axisALocal));
    const vec3 aB = Normalize(JointRotate(B.orientation, axisBLocal));
    const float theta = acosf(Clamp(Dot(aA, aB), -1.f, 1.f));
    if (theta <= maxCone + JOINT_ANGULAR_SLOP)
        return false;

    // aA × aB points so that a positive rotation of B increases theta. Positive C then gets a negative impulse.
    vec3 axis = Cross(aA, aB);
    const float axisLen = Length(axis);
    if (axisLen < 1.e-4f)
        return false;
    axis *= 1.f / axisLen;
    return ApplyJointPositionAxis(A, B, vec3(0.f), vec3(0.f), axis, theta - maxCone, JOINT_ANGULAR_SLOP, true);
}

quat JointQuatConjugate(const quat& q)
{
    return quat(-q.x, -q.y, -q.z, q.w);
}

vec3 JointQuatToRotVec(quat q, bool applyAngularSlop)
{
    if (q.w < 0.f)
        q = quat(-q.x, -q.y, -q.z, -q.w);
    const float w = Clamp(q.w, -1.f, 1.f);
    const float sinHalf = sqrtf(Max(0.f, 1.f - w * w));
    const float angle = 2.f * acosf(w);
    if (sinHalf < 1e-4f || (applyAngularSlop && angle < JOINT_ANGULAR_SLOP))
        return vec3(0.f);
    return vec3(q.x, q.y, q.z) * (angle / sinHalf);
}

void JointComputeBasis(const vec3& a, vec3& b, vec3& c)
{
    if (fabsf(a.x) >= 0.57735027f)
        b = vec3(a.y, -a.x, 0.f);
    else
        b = vec3(0.f, a.z, -a.y);
    b = Normalize(b);
    c = Cross(a, b);
}

float JointUnwrapAngle(float a, float ref)
{
    while (a - ref > Pi())
        a -= 2.f * Pi();
    while (a - ref < -Pi())
        a += 2.f * Pi();
    return a;
}

} // namespace Physics
} // namespace ECSEngine
