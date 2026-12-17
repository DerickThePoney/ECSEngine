#include "stdafx.h"

#include "RocketDrag.h"
#include "doctest.h"

using namespace ECSEngine;

namespace
{
constexpr float kEpsilon = 1e-4f;

const vec3 kNose(0.f, 1.f, 0.f);
const vec3 kWind(0.6f, 0.8f, 0.f);
constexpr float kAxial = 2.f;
constexpr float kBroadside = 4.f;
constexpr float kQ = 2.f;

RocketDrag::Part MakePart(const vec3& centerOfPressure, float axial, float broadside)
{
    RocketDrag::Part part;
    part.FNose = kNose;
    part.FCenterOfPressure = centerOfPressure;
    part.FAxialArea = axial;
    part.FBroadsideArea = broadside;
    return part;
}

float WindArea()
{
    return RocketDrag::PresentedArea(kAxial, kBroadside, kNose, kWind);
}

void CheckClose(const vec3& actual, const vec3& expected)
{
    CHECK(Length(actual - expected) < kEpsilon);
}
} // namespace

TEST_SUITE("RocketDrag")
{
    TEST_CASE("Nose-on and broadside use one area each")
    {
        CHECK(RocketDrag::PresentedArea(kAxial, kBroadside, kNose, vec3(0.f, 1.f, 0.f)) == doctest::Approx(kAxial));
        CHECK(RocketDrag::PresentedArea(kAxial, kBroadside, kNose, vec3(0.f, -1.f, 0.f)) == doctest::Approx(kAxial));
        CHECK(RocketDrag::PresentedArea(kAxial, kBroadside, kNose, vec3(1.f, 0.f, 0.f)) == doctest::Approx(kBroadside));
    }

    TEST_CASE("Thirty degrees blends axial and broadside")
    {
        const vec3 wind(Sin(Radians(30.f)), Cos(Radians(30.f)), 0.f);
        const float expected = kAxial * Cos(Radians(30.f)) + kBroadside * Sin(Radians(30.f));
        CHECK(RocketDrag::PresentedArea(kAxial, kBroadside, kNose, wind) == doctest::Approx(expected).epsilon(kEpsilon));
    }

    TEST_CASE("Center of pressure on the center of mass has no moment")
    {
        const vec3 com(3.f, 4.f, 5.f);
        const RocketDrag::Part part = MakePart(com, kAxial, kBroadside);
        const RocketDrag::ForceAndMoment drag = RocketDrag::Sum(&part, 1, kQ, kWind, com);

        CheckClose(drag.FForce, kWind * (-kQ * WindArea()));
        CheckClose(drag.FTorque, vec3(0.f));
    }

    TEST_CASE("Aft center of pressure matches the old weathercock sign")
    {
        constexpr float L = 1.5f;
        const vec3 com(0.f);
        const RocketDrag::Part part = MakePart(com - kNose * L, kAxial, kBroadside);
        const RocketDrag::ForceAndMoment drag = RocketDrag::Sum(&part, 1, kQ, kWind, com);

        const float area = WindArea();
        CheckClose(drag.FForce, kWind * (-kQ * area));
        CheckClose(drag.FTorque, L * kQ * area * Cross(kNose, kWind));
    }

    TEST_CASE("Opposite centers of pressure cancel the moment and add the force")
    {
        const RocketDrag::Part forward = MakePart(vec3(0.f, 2.f, 0.f), kAxial, kBroadside);
        const RocketDrag::Part aft = MakePart(vec3(0.f, -2.f, 0.f), kAxial, kBroadside);
        const RocketDrag::Part parts[2] = { forward, aft };

        const RocketDrag::ForceAndMoment one = RocketDrag::Sum(&forward, 1, kQ, kWind, vec3(0.f));
        const RocketDrag::ForceAndMoment both = RocketDrag::Sum(parts, 2, kQ, kWind, vec3(0.f));

        CHECK(Length(one.FTorque) > kEpsilon);
        CheckClose(both.FForce, one.FForce * 2.f);
        CheckClose(both.FTorque, vec3(0.f));
    }

    TEST_CASE("Dropping the aft part leaves the forward force and moment")
    {
        const RocketDrag::Part forward = MakePart(vec3(0.f, 2.f, 0.f), kAxial, kBroadside);
        const RocketDrag::Part aft = MakePart(vec3(0.f, -3.f, 0.f), 3.f, 5.f);
        const RocketDrag::Part stack[2] = { forward, aft };

        const RocketDrag::ForceAndMoment full = RocketDrag::Sum(stack, 2, kQ, kWind, vec3(0.f));
        const RocketDrag::ForceAndMoment kept = RocketDrag::Sum(&forward, 1, kQ, kWind, vec3(0.f));

        CHECK(Length(full.FForce - kept.FForce) > kEpsilon);
        CheckClose(kept.FForce, kWind * (-kQ * WindArea()));
        CheckClose(kept.FTorque, Cross(forward.FCenterOfPressure, kept.FForce));
    }

    TEST_CASE("A zero area adds neither force nor moment")
    {
        const RocketDrag::Part real = MakePart(vec3(0.f, -1.5f, 0.f), kAxial, kBroadside);
        RocketDrag::Part empty = MakePart(vec3(9.f, -4.f, 3.f), 0.f, 0.f);
        const RocketDrag::Part parts[2] = { real, empty };

        const RocketDrag::ForceAndMoment alone = RocketDrag::Sum(&real, 1, kQ, kWind, vec3(0.f));
        const RocketDrag::ForceAndMoment withEmpty = RocketDrag::Sum(parts, 2, kQ, kWind, vec3(0.f));
        const RocketDrag::ForceAndMoment onlyEmpty = RocketDrag::Sum(&empty, 1, kQ, kWind, vec3(0.f));

        CheckClose(withEmpty.FForce, alone.FForce);
        CheckClose(withEmpty.FTorque, alone.FTorque);
        CheckClose(onlyEmpty.FForce, vec3(0.f));
        CheckClose(onlyEmpty.FTorque, vec3(0.f));
    }
}
