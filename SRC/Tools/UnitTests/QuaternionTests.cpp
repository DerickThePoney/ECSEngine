#include "stdafx.h"

#include "Math/MathFunctions.h"
#include "Math/Matrix.h"
#include "Math/Quaternion.h"
#include "Math/QuaternionUtils.h"
#include "doctest.h"

using namespace ECSEngine;

TEST_SUITE("Quaternion tests")
{
    TEST_CASE("Quaternion Construction")
    {
        vec4 one(1.f);
        quat a(one);
        CHECK(a.x == 1.f);
        CHECK(a.y == 1.f);
        CHECK(a.z == 1.f);
        CHECK(a.w == 1.f);

        quat b(1.f, 1.f, 1.f, 1.f);
        CHECK(a == b);
    }

    TEST_CASE("Quaternion scalar multiplications")
    {
        vec4 one(1.f);
        quat a(one);
        quat b = a * 2.f;
        CHECK(b.x == 2.f);
        CHECK(b.y == 2.f);
        CHECK(b.z == 2.f);
        CHECK(b.w == 2.f);

        b *= 2.f;
        CHECK(b.x == 4.f);
        CHECK(b.y == 4.f);
        CHECK(b.z == 4.f);
        CHECK(b.w == 4.f);
    }

    TEST_CASE("Quaternion comparison")
    {
        vec4 one(1.f);
        quat q1(one);
        quat q2(one * 2.f);
        quat q3(one);

        SUBCASE("Equality")
        {
            const bool equal = q1 == q3;
            const bool diff = q2 == q1;
            CHECK(equal);
            CHECK(!diff);
        }
        SUBCASE("Difference")
        {
            const bool equal = q1 != q3;
            const bool diff = q2 != q1;
            CHECK(!equal);
            CHECK(diff);
        }

        SUBCASE("Matrix conversion")
        {
            quat q1(0.f, 0.f, 0.f, 1.f);
            mat4 m = (mat4)q1;
            CHECK(m.FValues[0] == 1.f);
            CHECK(m.FValues[1] == 0.f);
            CHECK(m.FValues[2] == 0.f);
            CHECK(m.FValues[3] == 0.f);

            CHECK(m.FValues[4] == 0.f);
            CHECK(m.FValues[5] == 1.f);
            CHECK(m.FValues[6] == 0.f);
            CHECK(m.FValues[7] == 0.f);

            CHECK(m.FValues[8] == 0.f);
            CHECK(m.FValues[9] == 0.f);
            CHECK(m.FValues[10] == 1.f);
            CHECK(m.FValues[11] == 0.f);

            CHECK(m.FValues[12] == 0.f);
            CHECK(m.FValues[13] == 0.f);
            CHECK(m.FValues[14] == 0.f);
            CHECK(m.FValues[15] == 1.f);
        }
    }

    TEST_CASE("Quaternion rotation")
    {
        const quat quarter(vec3(0.f, 0.f, 1.f), Pi() * 0.5f);
        CHECK(quarter.x == doctest::Approx(0.f).epsilon(1e-5f));
        CHECK(quarter.y == doctest::Approx(0.f).epsilon(1e-5f));
        CHECK(quarter.z == doctest::Approx(Sin(Pi() * 0.25f)).epsilon(1e-5f));
        CHECK(quarter.w == doctest::Approx(Cos(Pi() * 0.25f)).epsilon(1e-5f));

        const quat half = quarter * quarter;
        CHECK(half.x == doctest::Approx(0.f).epsilon(1e-5f));
        CHECK(half.y == doctest::Approx(0.f).epsilon(1e-5f));
        CHECK(half.z == doctest::Approx(1.f).epsilon(1e-5f));
        CHECK(half.w == doctest::Approx(0.f).epsilon(1e-5f));

        const quat identity = quarter * Conjugate(quarter);
        CHECK(identity.x == doctest::Approx(0.f).epsilon(1e-5f));
        CHECK(identity.y == doctest::Approx(0.f).epsilon(1e-5f));
        CHECK(identity.z == doctest::Approx(0.f).epsilon(1e-5f));
        CHECK(identity.w == doctest::Approx(1.f).epsilon(1e-5f));

        const quat scaled = Normalize(quarter * 4.f);
        CHECK(Dot(scaled, scaled) == doctest::Approx(1.f));
        CHECK(Dot(scaled, quarter) == doctest::Approx(1.f));

        CHECK(Lerp(quarter, half, 0.f) == quarter);
        CHECK(Lerp(quarter, half, 1.f) == half);

        const quat cancelled = quarter + Conjugate(quarter);
        CHECK(cancelled.z == doctest::Approx(0.f).epsilon(1e-5f));
        CHECK(cancelled.w == doctest::Approx(2.f * quarter.w).epsilon(1e-5f));

        CHECK(AddVectorToQuaternion(quarter, vec3(0.f)) == quarter);

        const mat4 asMatrix = static_cast<mat4>(quarter);
        const vec4 rotated = asMatrix * vec4(1.f, 0.f, 0.f, 0.f);
        CHECK(rotated.x == doctest::Approx(0.f).epsilon(1e-4f));
        CHECK(rotated.y == doctest::Approx(1.f).epsilon(1e-4f));
        CHECK(rotated.z == doctest::Approx(0.f).epsilon(1e-4f));
        CHECK(rotated.w == doctest::Approx(0.f).epsilon(1e-4f));

        const float alignment = Dot(quat::FromMat4(asMatrix), quarter);
        const bool sameRotation = alignment == doctest::Approx(1.f).epsilon(1e-4f) || alignment == doctest::Approx(-1.f).epsilon(1e-4f);
        CHECK(sameRotation);
    }

    void CheckQuat(const quat& actual, const quat& expected)
    {
        CHECK(actual.x == doctest::Approx(expected.x).epsilon(1e-5f));
        CHECK(actual.y == doctest::Approx(expected.y).epsilon(1e-5f));
        CHECK(actual.z == doctest::Approx(expected.z).epsilon(1e-5f));
        CHECK(actual.w == doctest::Approx(expected.w).epsilon(1e-5f));
    }

    TEST_CASE("Quaternion in-place multiply")
    {
        const quat q(0.2f, -0.4f, 0.6f, 0.8f);
        const quat r(-0.1f, 0.3f, 0.5f, -0.7f);
        quat assigned = q;
        assigned *= r;
        const quat product = q * r;
        CheckQuat(assigned, product);

        const quat swapped = r * q;
        const bool same = swapped.x == doctest::Approx(product.x).epsilon(1e-5f) && swapped.y == doctest::Approx(product.y).epsilon(1e-5f) &&
              swapped.z == doctest::Approx(product.z).epsilon(1e-5f) && swapped.w == doctest::Approx(product.w).epsilon(1e-5f);
        CHECK(!same);
    }

    TEST_CASE("AddVectorToQuaternion nonzero")
    {
        const quat q(0.1f, 0.2f, 0.3f, 0.9f);
        const vec3 v(0.4f, -0.2f, 0.5f);
        const quat pure(v.x, v.y, v.z, 0.f);
        CheckQuat(AddVectorToQuaternion(q, v), q + (pure * q) * 0.5f);
    }
}