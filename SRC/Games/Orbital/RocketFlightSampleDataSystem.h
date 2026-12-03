#pragma once
#include "ECSCore/ModuleSystem.h"

namespace ECSEngine
{
class RocketFlightSampleDataSystem : public ModuleSystem
{
public:
    RocketFlightSampleDataSystem();

    // Active vessel, debris, root orientation, inertia, and the engine. Orbit is filled by CapturePreForceOrbit.
    void CapturePreForce();

    // Altitude, density, dynamic pressure, and the Kepler state on the pre-force phase. Call after the sphere-of-influence test.
    void CapturePreForceOrbit();

    // Vessel position, velocity, and mass on the pre-force phase. Leaves inertia, engines, and the orbit alone.
    void CaptureKinematics();

    // Post-physics vessel pose, mass, and orbit. Inertia and the engine ids are copied from the pre-force phase.
    void CapturePostPhysics();
};
} // namespace ECSEngine
