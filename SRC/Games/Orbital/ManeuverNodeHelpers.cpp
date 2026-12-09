#include "stdafx.h"

#include "ManeuverNodeHelpers.h"

namespace ECSEngine
{
namespace ManeuverNodeHelpers
{

bool ManeuverBurnWorldDeltaV(const vec3& relativePosition, const vec3& relativeVelocity, const vec3& burnCommand, vec3& outDeltaV)
{
    if (LengthSq(burnCommand) < 1.e-4f || LengthSq(relativePosition) < 1.e-4f || LengthSq(relativeVelocity) < 1.e-4f)
        return false;

    const vec3 normal = Cross(relativePosition, relativeVelocity);
    if (LengthSq(normal) < 1.e-4f)
        return false;

    const vec3 progradeDir = Normalize(relativeVelocity);
    const vec3 normalDir = Normalize(normal);
    const vec3 radialDir = Normalize(relativePosition);
    outDeltaV = progradeDir * burnCommand.x + normalDir * burnCommand.y + radialDir * burnCommand.z;
    return LengthSq(outDeltaV) >= 1.e-4f;
}

bool BurnCommandFromWorldDeltaV(const vec3& relativePosition, const vec3& relativeVelocity, const vec3& WorldDV, vec3& outBurnCommand)
{
    if (LengthSq(relativePosition) < 1.e-4f || LengthSq(relativeVelocity) < 1.e-4f)
        return false;

    const vec3 normal = Cross(relativePosition, relativeVelocity);
    if (LengthSq(normal) < 1.e-4f)
        return false;

    vec3 progradeDir = Normalize(relativeVelocity);
    vec3 normalDir = Normalize(normal);
    vec3 radialDir = Normalize(relativePosition);
    const float c = Dot(progradeDir, radialDir);
    const float denom = 1 - c * c;
    if (denom < 1e-4f)
        return false;

    outBurnCommand.x = (Dot(WorldDV, progradeDir) - c * Dot(WorldDV, radialDir)) / denom;
    outBurnCommand.y = Dot(WorldDV, normalDir);
    outBurnCommand.z = (Dot(WorldDV, radialDir) - c * Dot(WorldDV, progradeDir)) / denom;

    return true;
}

} // namespace ManeuverNodeHelpers
} // namespace ECSEngine
