#pragma once

#include "Math/Vector.h"

namespace ECSEngine
{
namespace ManeuverNodeHelpers
{

// BurnCommand is m/s of prograde (x), normal (y) and radial out (z) in the parent frame at the node.
// The directions are the SAS ones: velocity, r × v, and r. outDeltaV is that combination in world axes.
bool ManeuverBurnWorldDeltaV(const vec3& relativePosition, const vec3& relativeVelocity, const vec3& burnCommand, vec3& outDeltaV);
bool BurnCommandFromWorldDeltaV(const vec3& relativePosition, const vec3& relativeVelocity, const vec3& WorldDV, vec3& outBurnCommand);

} // namespace ManeuverNodeHelpers
} // namespace ECSEngine
