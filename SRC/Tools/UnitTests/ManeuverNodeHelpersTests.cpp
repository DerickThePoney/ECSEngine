#include "stdafx.h"

#include "ManeuverNodeHelpers.h"
#include "Math/MathFunctions.h"
#include "Math/Vector.h"
#include "doctest.h"

using namespace ECSEngine;

namespace
{
constexpr float kEpsilon = 1e-4f;

// Position along x, velocity with both a radial and a prograde part, so the two axes are not perpendicular.
const vec3 kPosition(1000.f, 0.f, 0.f);
const vec3 kAngledVelocity(40.f, 0.f, 80.f);
const vec3 kCommand(30.f, -4.f, 12.f);

void CheckRoundTrip(const vec3& relativePosition, const vec3& relativeVelocity, const vec3& command)
{
    vec3 world;
    REQUIRE(ManeuverNodeHelpers::ManeuverBurnWorldDeltaV(relativePosition, relativeVelocity, command, world));

    vec3 back;
    REQUIRE(ManeuverNodeHelpers::BurnCommandFromWorldDeltaV(relativePosition, relativeVelocity, world, back));
    CHECK(Length(back - command) < kEpsilon);
}
} // namespace

TEST_SUITE("ManeuverNodeHelpers")
{
    TEST_CASE("Round-trip when prograde and radial are perpendicular")
    {
        const vec3 velocity(0.f, 0.f, 100.f);
        CheckRoundTrip(kPosition, velocity, kCommand);
    }

    TEST_CASE("Round-trip when prograde and radial are not perpendicular")
    {
        CheckRoundTrip(kPosition, kAngledVelocity, kCommand);
    }

    TEST_CASE("Pure prograde impulse writes no radial component")
    {
        const vec3 worldDv = Normalize(kAngledVelocity) * 12.f;

        vec3 command;
        REQUIRE(ManeuverNodeHelpers::BurnCommandFromWorldDeltaV(kPosition, kAngledVelocity, worldDv, command));
        CHECK(Length(command - vec3(12.f, 0.f, 0.f)) < kEpsilon);

        vec3 rebuilt;
        REQUIRE(ManeuverNodeHelpers::ManeuverBurnWorldDeltaV(kPosition, kAngledVelocity, command, rebuilt));
        CHECK(Length(rebuilt - worldDv) < kEpsilon);
    }

    TEST_CASE("Parallel position and velocity is rejected")
    {
        const vec3 velocity(25.f, 0.f, 0.f);
        vec3 command;
        CHECK_FALSE(ManeuverNodeHelpers::BurnCommandFromWorldDeltaV(kPosition, velocity, vec3(1.f, 0.f, 0.f), command));

        vec3 world;
        CHECK_FALSE(ManeuverNodeHelpers::ManeuverBurnWorldDeltaV(kPosition, velocity, vec3(1.f, 0.f, 0.f), world));
    }
}
