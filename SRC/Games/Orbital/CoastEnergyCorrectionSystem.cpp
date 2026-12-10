#include "stdafx.h"

#include "CoastEnergyCorrectionSystem.h"

#include "CoastEnergyCorrection.h"
#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "PlanetGravityModule.h"
#include "RocketFlightSampledDataModule.h"
#include "RocketManagerModule.h"
#include "TimeWarpManager.h"

namespace ECSEngine
{

CoastEnergyCorrectionSystem::CoastEnergyCorrectionSystem()
{
    RegisterDependency<RocketManagerModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RocketFlightSampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RigidbodyModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetGravityModule>(EEntityWorlds::STANDARD);
}

void CoastEnergyCorrectionSystem::VirtualUpdate()
{
    ModuleSystem::VirtualUpdate();

    ModuleAccessor<RocketManagerModule> rockets(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketFlightSampledDataModule> samples(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodies(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetGravityModule> gravities(EEntityWorlds::STANDARD);

    const bool bIsWarping = TimeWarpManager::Instance().CurrentTimeWarpMultiplier() > 1.f;
    foreachitem(rocket, rockets)
    {
        if (bIsWarping)
        {
            rocket.SetCoastEnergyHeld(false);
            continue;
        }

        RocketFlightSampledDataModule* const sample = samples[rocket.UnitId()];
        AssertRelease(sample != nullptr);

        // clear the flag if needed
        if (rocket.EngineFiring() || sample->PreForce().FDensity != 0.f || !sample->PreForce().FbParentPoseValid || !sample->PreForce().FOrbit.FbActive)
        {
            rocket.SetCoastEnergyHeld(false);
            continue;
        }

        // save the specific energy wanted
        if (!rocket.CoastEnergyHeld())
        {
            rocket.SetCoastSpecificEnergy(sample->PreForce().FOrbit.FOrbitalEnergy);
            rocket.SetCoastEnergyHeld(true);
        }

        // compute the new velocity and position for the rocket
        vec3 rocketPos, rocketVel;
        if (!rocket.ComputeActiveCenterOfMass(rigidbodies, rocketPos, &rocketVel))
            continue;

        // compute relative position and velocity
        vec3 relativePos, relativeVel;
        relativePos = rocketPos - sample->PreForce().FParentPosition;
        relativeVel = rocketVel - sample->PreForce().FParentVelocity;

        // Radial delta that puts the parent-relative energy back. The same delta on every active body
        // leaves nozzle and joint velocities alone.
        vec3 velocityCorrection;
        if (CoastEnergyCorrection::TryRestoreRadialEnergy(relativePos, relativeVel, sample->PreForce().FOrbit.FMu, rocket.CoastSpecificEnergy(), velocityCorrection))
        {
            rocket.ApplyImpulseToAllActiveBodies(rigidbodies, velocityCorrection, true);
        }
    }
}
} // namespace ECSEngine
