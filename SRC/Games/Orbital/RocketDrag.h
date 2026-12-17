#pragma once

#include "Math/Vector.h"

namespace ECSEngine
{
namespace RocketDrag
{

// World-space contribution of one part. Nose is that body's +Y. The center of pressure is already in world.
struct Part
{
    vec3 FNose;
    vec3 FCenterOfPressure;
    float FAxialArea = 0.f;
    float FBroadsideArea = 0.f;
};

// Force is along -vHat. Torque is the moment of that force about the group center of mass.
struct ForceAndMoment
{
    vec3 FForce;
    vec3 FTorque;
};

float PresentedArea(float axialArea, float broadsideArea, const vec3& nose, const vec3& vHat);

ForceAndMoment Sum(const Part* parts, int count, float q, const vec3& vHat, const vec3& groupCom);

} // namespace RocketDrag
} // namespace ECSEngine
