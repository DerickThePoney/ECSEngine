#pragma once

namespace ECSEngine
{
namespace CoastEnergyCorrection
{
// Velocity to add to relativeVel so the specific energy at relativePos becomes EnergyRef.
// The tangential part cancels, so this is only the radial change. False leaves outVelocityCorrection untouched.
bool TryRestoreRadialEnergy(const vec3& relativePos, const vec3& relativeVel, const double Mu, const double EnergyRef, vec3& outVelocityCorrection);
}
} // namespace ECSEngine