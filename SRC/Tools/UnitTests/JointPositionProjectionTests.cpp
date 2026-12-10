#include "stdafx.h"

#include "Physics/JointBatchHelpers.h"
#include "Math/MathFunctions.h"
#include "Math/Matrix.h"
#include "Math/Quaternion.h"
#include "Math/Vector.h"
#include "doctest.h"

using namespace ECSEngine;
using namespace ECSEngine::Physics;

namespace
{

const quat kIdentity(0.f, 0.f, 0.f, 1.f);
const vec3 kZero(0.f);
const vec3 kAxisX(1.f, 0.f, 0.f);
const vec3 kAxisY(0.f, 1.f, 0.f);
const vec3 kAxisZ(0.f, 0.f, 1.f);

JointPositionBody MakeBody(const vec3& center, const quat& orientation, float invMass)
{
    JointPositionBody body;
    JointLoadPositionBody(body, center, orientation, invMass, invMass == 0.f ? mat3(0.f) : mat3::Identity());
    return body;
}

float ApproachSlop(float error, float slop, int iterations)
{
    float C = fabsf(error);
    for (int i = 0; i < iterations; ++i)
    {
        if (C <= slop)
            break;
        C = slop + (1.f - JOINT_BAUMGARTE) * (C - slop);
    }
    return C;
}

bool ProjectWeld(JointPositionBody& A, JointPositionBody& B, const quat& bindRelative)
{
    const vec3 rA = JointRotate(A.orientation, kZero);
    const vec3 rB = JointRotate(B.orientation, kZero);
    const vec3 separation = (B.center + rB) - (A.center + rA);
    const bool point = ApplyJointPointSeparation(A, B, rA, rB, separation);
    const bool angular = ApplyWeldAngularPosition(A, B, bindRelative);
    return point || angular;
}

} // namespace

TEST_SUITE("Joint position projection")
{
    TEST_CASE("An axis inside slop does not move")
    {
        JointPositionBody A = MakeBody(kZero, kIdentity, 1.f);
        JointPositionBody B = MakeBody(vec3(0.004f, 0.f, 0.f), kIdentity, 1.f);

        CHECK_FALSE(ApplyJointPositionAxis(A, B, kZero, kZero, kAxisX, 0.004f, JOINT_LINEAR_SLOP, false));
        CHECK(A.center.x == 0.f);
        CHECK(B.center.x == 0.004f);
    }

    TEST_CASE("One call closes the Baumgarte fraction of the excess, split by inverse mass")
    {
        const float gap = 0.04f;
        const float excess = gap - JOINT_LINEAR_SLOP;
        const float closed = JOINT_BAUMGARTE * excess;

        JointPositionBody A = MakeBody(kZero, kIdentity, 1.f);
        JointPositionBody B = MakeBody(vec3(gap, 0.f, 0.f), kIdentity, 1.f);
        REQUIRE(ApplyJointPositionAxis(A, B, kZero, kZero, kAxisX, gap, JOINT_LINEAR_SLOP, false));

        CHECK(fabsf(A.center.x - closed * 0.5f) < 1.e-5f);
        CHECK(fabsf(B.center.x - (gap - closed * 0.5f)) < 1.e-5f);
        CHECK(A.orientation == kIdentity);
        CHECK(B.orientation == kIdentity);
    }

    TEST_CASE("A fixed partner leaves the whole correction on the dynamic body")
    {
        const float gap = 0.04f;
        const float excess = gap - JOINT_LINEAR_SLOP;
        const float closed = JOINT_BAUMGARTE * excess;

        JointPositionBody A = MakeBody(kZero, kIdentity, 0.f);
        JointPositionBody B = MakeBody(vec3(gap, 0.f, 0.f), kIdentity, 1.f);
        REQUIRE(ApplyJointPositionAxis(A, B, kZero, kZero, kAxisX, gap, JOINT_LINEAR_SLOP, false));

        CHECK(A.center.x == 0.f);
        CHECK(fabsf(B.center.x - (gap - closed)) < 1.e-5f);
    }

    TEST_CASE("A ball point correction leaves orientation alone when the anchors already meet")
    {
        const quat turned(kAxisY, 30.f * Pi() / 180.f);
        JointPositionBody A = MakeBody(kZero, kIdentity, 1.f);
        JointPositionBody B = MakeBody(kZero, turned, 1.f);

        CHECK_FALSE(ApplyJointPointSeparation(A, B, kZero, kZero, kZero));
        CHECK(A.orientation == kIdentity);
        CHECK(B.orientation == turned);
    }

    TEST_CASE("A weld iteration run brings a gap and a bind error to the slop")
    {
        const float gap = 0.05f;
        const float tilt = 5.f * Pi() / 180.f;
        JointPositionBody A = MakeBody(kZero, kIdentity, 1.f);
        JointPositionBody B = MakeBody(vec3(gap, 0.f, 0.f), quat(kAxisZ, tilt), 1.f);

        for (int i = 0; i < JOINT_POSITION_ITERATIONS; ++i)
            ProjectWeld(A, B, kIdentity);

        const float separation = Length((B.center + JointRotate(B.orientation, kZero)) - (A.center + JointRotate(A.orientation, kZero)));
        const float angle = Length(JointWeldAngularError(A.orientation, B.orientation, kIdentity));
        const float expectedGap = ApproachSlop(gap, JOINT_LINEAR_SLOP, JOINT_POSITION_ITERATIONS);
        const float expectedAngle = ApproachSlop(tilt, JOINT_ANGULAR_SLOP, JOINT_POSITION_ITERATIONS);

        CHECK(fabsf(separation - expectedGap) < 1.e-4f);
        CHECK(fabsf(angle - expectedAngle) < 1.e-3f);
        CHECK(separation < gap);
        CHECK(angle < tilt);
    }

    TEST_CASE("Two welds in a chain both close")
    {
        const float gap = 0.05f;
        JointPositionBody A = MakeBody(kZero, kIdentity, 1.f);
        JointPositionBody B = MakeBody(vec3(gap, 0.f, 0.f), kIdentity, 1.f);
        JointPositionBody C = MakeBody(vec3(gap * 2.f, 0.f, 0.f), kIdentity, 1.f);

        for (int i = 0; i < JOINT_POSITION_ITERATIONS; ++i)
        {
            ProjectWeld(A, B, kIdentity);
            ProjectWeld(B, C, kIdentity);
        }

        const float gapAB = fabsf(B.center.x - A.center.x);
        const float gapBC = fabsf(C.center.x - B.center.x);
        CHECK(gapAB < gap * 0.5f);
        CHECK(gapBC < gap * 0.5f);
        CHECK(gapAB > JOINT_LINEAR_SLOP * 0.5f);
        CHECK(gapBC > JOINT_LINEAR_SLOP * 0.5f);
    }

    TEST_CASE("Hinge swing aligns the pin and leaves the spin")
    {
        const float spin = 20.f * Pi() / 180.f;
        const float swing = 5.f * Pi() / 180.f;
        const quat qB = quat(kAxisY, spin) * quat(kAxisX, swing);
        JointPositionBody A = MakeBody(kZero, kIdentity, 1.f);
        JointPositionBody B = MakeBody(kZero, qB, 1.f);

        const float spinBefore = HingeAngle(A.orientation, B.orientation, kAxisY, kAxisX, kAxisX, 0.f, 0.f);
        for (int i = 0; i < JOINT_POSITION_ITERATIONS; ++i)
            ApplyHingeSwingPosition(A, B, kAxisY, kAxisY);

        const vec3 aA = Normalize(JointRotate(A.orientation, kAxisY));
        const vec3 aB = Normalize(JointRotate(B.orientation, kAxisY));
        const float swingAfter = acosf(Clamp(Dot(aA, aB), -1.f, 1.f));
        const float spinAfter = HingeAngle(A.orientation, B.orientation, kAxisY, kAxisX, kAxisX, 0.f, spinBefore);

        CHECK(swingAfter < JOINT_ANGULAR_SLOP * 2.f);
        CHECK(fabsf(spinAfter - spinBefore) < 2.f * Pi() / 180.f);
    }

    TEST_CASE("A hinge stop pulls only from outside the range")
    {
        const vec3 axis = kAxisY;
        const vec3 ref = kAxisX;
        const float lower = -0.5f;
        const float upper = 0.f;
        const float past = 10.f * Pi() / 180.f;

        JointPositionBody fixedBody = MakeBody(kZero, kIdentity, 0.f);
        JointPositionBody lowerBody = MakeBody(kZero, quat(axis, lower - past), 1.f);
        JointPositionBody upperBody = MakeBody(kZero, quat(axis, upper + past), 1.f);
        JointPositionBody insideBody = MakeBody(kZero, quat(axis, -0.25f), 1.f);
        const quat insideOrientation = insideBody.orientation;

        const float lowerBefore = HingeAngle(fixedBody.orientation, lowerBody.orientation, axis, ref, ref, 0.f, lower - past);
        const float upperBefore = HingeAngle(fixedBody.orientation, upperBody.orientation, axis, ref, ref, 0.f, upper + past);

        for (int i = 0; i < JOINT_POSITION_ITERATIONS; ++i)
        {
            ApplyHingeStopPosition(fixedBody, lowerBody, axis, ref, ref, 0.f, lower, upper, lowerBefore);
            ApplyHingeStopPosition(fixedBody, upperBody, axis, ref, ref, 0.f, lower, upper, upperBefore);
            CHECK_FALSE(ApplyHingeStopPosition(fixedBody, insideBody, axis, ref, ref, 0.f, lower, upper, -0.25f));
        }

        const float lowerAfter = HingeAngle(fixedBody.orientation, lowerBody.orientation, axis, ref, ref, 0.f, lowerBefore);
        const float upperAfter = HingeAngle(fixedBody.orientation, upperBody.orientation, axis, ref, ref, 0.f, upperBefore);

        CHECK(lowerAfter > lowerBefore);
        CHECK(upperAfter < upperBefore);
        CHECK(lowerAfter < upper);
        CHECK(upperAfter > lower);
        CHECK(insideBody.orientation == insideOrientation);
    }

    TEST_CASE("Limit bias is negative on both sides of the stop")
    {
        const float upperBias = JointLimitBias(0.2f, 0.1f);
        const float lowerBias = JointLimitBias(-0.2f, 0.1f);
        CHECK(upperBias < 0.f);
        CHECK(lowerBias < 0.f);
        CHECK(fabsf(upperBias - lowerBias) < 1.e-6f);

        // At rest the velocity impulse is -M * bias. A negative bias is a positive impulse, along -aA at the upper stop.
        CHECK(-upperBias > 0.f);
    }

    TEST_CASE("A ball cone pulls only from outside the limit")
    {
        const float maxCone = 4.f * Pi() / 180.f;
        const float past = 10.f * Pi() / 180.f;
        const vec3 tiltAxis = kAxisX;

        JointPositionBody fixedBody = MakeBody(kZero, kIdentity, 0.f);
        JointPositionBody outsideBody = MakeBody(kZero, quat(tiltAxis, maxCone + past), 1.f);
        JointPositionBody insideBody = MakeBody(kZero, quat(tiltAxis, maxCone * 0.5f), 1.f);
        const quat insideOrientation = insideBody.orientation;

        auto ConeAngle = [](const JointPositionBody& A, const JointPositionBody& B) {
            const vec3 aA = Normalize(JointRotate(A.orientation, kAxisY));
            const vec3 aB = Normalize(JointRotate(B.orientation, kAxisY));
            return acosf(Clamp(Dot(aA, aB), -1.f, 1.f));
        };

        const float outsideBefore = ConeAngle(fixedBody, outsideBody);
        for (int i = 0; i < JOINT_POSITION_ITERATIONS; ++i)
        {
            ApplyBallConePosition(fixedBody, outsideBody, kAxisY, kAxisY, maxCone);
            CHECK_FALSE(ApplyBallConePosition(fixedBody, insideBody, kAxisY, kAxisY, maxCone));
        }

        const float outsideAfter = ConeAngle(fixedBody, outsideBody);
        CHECK(outsideAfter < outsideBefore);
        CHECK(outsideAfter < maxCone + JOINT_ANGULAR_SLOP * 2.f);
        CHECK(insideBody.orientation == insideOrientation);
    }
}
