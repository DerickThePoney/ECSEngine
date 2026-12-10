#include "stdafx.h"

#include "CoastEnergyCorrection.h"

namespace ECSEngine
{
namespace CoastEnergyCorrection
{
bool TryRestoreRadialEnergy(const vec3& relativePos, const vec3& relativeVel, const double Mu, const double EnergyRef, vec3& outVelocityCorrection)
{
    // Same floors as KeplerPropagator::TryCapture. A non-positive mu, a position on the parent,
    // or a radial fall has no orbit whose energy can be put back.
    if (Mu <= 0.0)
        return false;

    const double rSq = (double)LengthSq(relativePos);
    if (rSq < 1e-6)
        return false;

    const double hSq = (double)LengthSq(Cross(relativePos, relativeVel));
    if (hSq < 1e-4)
        return false;

    const double r = sqrt(rSq);
    const vec3 radialDir = relativePos / (float)r;

    // Signed speed along the radius. |vt|² is the rest of the speed, and it is left unchanged.
    const double vr = (double)Dot(radialDir, relativeVel);
    const double vtSq = (double)LengthSq(relativeVel) - vr * vr;

    // ε = (vr² + |vt|²) / 2 − μ / r, solved for the radial speed at the position the step just produced.
    const double vrSq = 2.0 * (EnergyRef + Mu / r) - vtSq;

    // A hair below zero is rounding on a circular orbit. Far below zero, this radius is outside the held orbit.
    constexpr double kVrSqSlop = 1e-6;
    if (vrSq < -kVrSqSlop)
        return false;

    // The new relative velocity is radialDir * vrNew + vt. Subtracting the current velocity cancels vt,
    // so the correction the bodies need is only the change in radial speed.
    const double vrNew = copysign(sqrt(Max(0.0, vrSq)), vr);
    outVelocityCorrection = radialDir * (float)(vrNew - vr);
    return true;
}
} // namespace CoastEnergyCorrection
} // namespace ECSEngine
