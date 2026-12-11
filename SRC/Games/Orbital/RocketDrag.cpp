#include "stdafx.h"

#include "RocketDrag.h"

namespace ECSEngine
{
namespace RocketDrag
{

float PresentedArea(float axialArea, float broadsideArea, const vec3& nose, const vec3& vHat)
{
    const float alignment = Min(1.f, fabs(Dot(nose, vHat)));
    return axialArea * alignment + broadsideArea * sqrt(1.f - alignment * alignment);
}

ForceAndMoment Sum(const Part* parts, int count, float q, const vec3& vHat, const vec3& groupCom)
{
    ForceAndMoment sum;
    if (parts == nullptr || count <= 0)
        return sum;

    for (int i = 0; i < count; ++i)
    {
        const float area = PresentedArea(parts[i].FAxialArea, parts[i].FBroadsideArea, parts[i].FNose, vHat);
        const vec3 force = vHat * (-q * area);
        sum.FForce += force;
        sum.FTorque += Cross(parts[i].FCenterOfPressure - groupCom, force);
    }

    return sum;
}

} // namespace RocketDrag
} // namespace ECSEngine
