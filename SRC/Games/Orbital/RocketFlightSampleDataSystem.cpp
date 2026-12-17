#include "stdafx.h"

#include "RocketFlightSampleDataSystem.h"

#include "Common/Profiling.h"
#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "Physics/PhysicsAPI.h"
#include "PlanetAtmosphereModule.h"
#include "PlanetGravityModule.h"
#include "PlanetaryBodySampledDataModule.h"
#include "RocketFlightSampledDataModule.h"
#include "RocketManagerModule.h"

namespace ECSEngine
{
namespace
{
void FillGroupSample(RocketGroupSample& out, const vec3& position, const vec3& velocity, const float mass, const bool bValid)
{
    out.FPosition = position;
    out.FVelocity = velocity;
    out.FMass = mass;
    out.FbValid = bValid;
}

void FillVessel(RocketGroupSample& out, RocketManagerModule& rocket, ModuleAccessor<RigidbodyModule>& rigidbodies)
{
    vec3 position;
    vec3 velocity;
    float mass = 0.f;
    const bool bValid = rocket.ComputeActiveCenterOfMass(rigidbodies, position, &velocity, &mass);
    FillGroupSample(out, position, velocity, mass, bValid);
}

void FillRootOrientation(RocketFlightPhaseSample& phase, RocketManagerModule& rocket, ModuleAccessor<RigidbodyModule>& rigidbodies)
{
    if (!phase.FVessel.FbValid || rocket.ActivePartsSize() == 0)
        return;

    const RigidbodyModule* rootBody = rigidbodies[rocket.RootId()];
    AssertRelease(rootBody != nullptr);
    const bool bOrientation = Physics::GetBodyOrientation(rootBody->BodyHandle(), phase.FRootOrientation);
    AssertRelease(bOrientation);
}

void FillEngines(RocketFlightPhaseSample& phase, RocketManagerModule& rocket)
{
    phase.FActiveEngines.clear();
    rocket.ActiveEngines(phase.FActiveEngines);
    phase.FActiveEngineJoints.clear();
    rocket.ActiveEngineJointHandles(phase.FActiveEngineJoints);
    AssertRelease(phase.FActiveEngineJoints.size() == phase.FActiveEngines.size());
}

void FillInertia(RocketFlightPhaseSample& phase, RocketManagerModule& rocket, ModuleAccessor<RigidbodyModule>& rigidbodies)
{
    phase.FbInertiaValid = false;
    if (!phase.FVessel.FbValid)
        return;

    phase.FbInertiaValid = rocket.ComputeActiveInertiaTensor(rigidbodies, phase.FVessel.FPosition, phase.FInertiaWorld);
}

void FillOrbit(RocketFlightPhaseSample& phase,
      RocketManagerModule& rocket,
      ModuleAccessor<RigidbodyModule>& rigidbodies,
      ModuleAccessor<PlanetaryBodySampledDataModule>& bodySamples,
      ModuleAccessor<PlanetGravityModule>& gravities,
      ModuleAccessor<PlanetAtmosphereModule>& atmospheres)
{
    phase.FParentId = rocket.CurrentGravityTarget();
    phase.FParentPosition = vec3(0.f);
    phase.FParentVelocity = vec3(0.f);
    phase.FbParentPoseValid = false;
    phase.FAltitude = 0.f;
    phase.FDensity = 0.f;
    phase.FDynamicPressure = 0.f;
    phase.FOrbit = KeplerPropagatorState{ };

    if (!phase.FVessel.FbValid || !phase.FParentId.Valid())
        return;

    const PlanetGravityModule* gravity = gravities[phase.FParentId];
    AssertRelease(gravity != nullptr);

    vec3 parentPosition;
    vec3 parentVelocity;
    const PlanetaryBodySampledDataModule* bodySample = bodySamples[phase.FParentId];
    AssertRelease(bodySample != nullptr);
    if (bodySample->Sample().FbValid)
    {
        parentPosition = bodySample->Sample().FPosition;
        parentVelocity = bodySample->Sample().FVelocity;
    }
    else
    {
        const RigidbodyModule* parentBody = rigidbodies[phase.FParentId];
        AssertRelease(parentBody != nullptr);
        if (!Physics::GetBodyCenterOfMass(parentBody->BodyHandle(), parentPosition) || !Physics::GetBodyVelocity(parentBody->BodyHandle(), parentVelocity))
            return;
    }

    phase.FParentPosition = parentPosition;
    phase.FParentVelocity = parentVelocity;
    phase.FbParentPoseValid = true;

    const vec3 offset = phase.FVessel.FPosition - parentPosition;
    phase.FAltitude = Length(offset) - gravity->PlanetRadius();

    const PlanetAtmosphereModule* atmosphere = atmospheres[phase.FParentId];
    if (atmosphere != nullptr)
        phase.FDensity = atmosphere->DensityAt(Max(0.f, phase.FAltitude));

    const vec3 relativeVelocity = phase.FVessel.FVelocity - parentVelocity;
    phase.FDynamicPressure = 0.5f * phase.FDensity * LengthSq(relativeVelocity);

    const dvec3 parentPositionD(parentPosition.x, parentPosition.y, parentPosition.z);
    const dvec3 parentVelocityD(parentVelocity.x, parentVelocity.y, parentVelocity.z);
    const dvec3 vesselPositionD(phase.FVessel.FPosition.x, phase.FVessel.FPosition.y, phase.FVessel.FPosition.z);
    const dvec3 vesselVelocityD(phase.FVessel.FVelocity.x, phase.FVessel.FVelocity.y, phase.FVessel.FVelocity.z);
    KeplerPropagator::TryCapture(phase.FOrbit, parentPositionD, parentVelocityD, vesselPositionD, vesselVelocityD, gravity->PlanetGravityConstant());
}

RocketFlightSampledDataModule* SampleModule(ModuleAccessor<RocketFlightSampledDataModule>& samples, const RocketManagerModule& rocket)
{
    RocketFlightSampledDataModule* sample = samples[rocket.UnitId()];
    AssertRelease(sample != nullptr);
    return sample;
}
} // namespace

RocketFlightSampleDataSystem::RocketFlightSampleDataSystem()
{
    RegisterDependency<RocketManagerModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RocketFlightSampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RigidbodyModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetaryBodySampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetGravityModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetAtmosphereModule>(EEntityWorlds::STANDARD);
}

void RocketFlightSampleDataSystem::CapturePreForce()
{
    SCOPED_PROFILE(RocketFlightSampleDataSystem::CapturePreForce);
    LockControllers();

    ModuleAccessor<RocketManagerModule> rockets(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketFlightSampledDataModule> samples(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodies(EEntityWorlds::STANDARD);

    foreachitem(rocket, rockets)
    {
        RocketFlightSampledDataModule* sample = SampleModule(samples, rocket);
        RocketFlightPhaseSample& phase = sample->PreForce();
        FillVessel(phase.FVessel, rocket, rigidbodies);
        FillRootOrientation(phase, rocket, rigidbodies);
        FillEngines(phase, rocket);
        FillInertia(phase, rocket, rigidbodies);
        phase.FParentId = EntityId();
        phase.FParentPosition = vec3(0.f);
        phase.FParentVelocity = vec3(0.f);
        phase.FbParentPoseValid = false;
        phase.FAltitude = 0.f;
        phase.FDensity = 0.f;
        phase.FDynamicPressure = 0.f;
        phase.FOrbit = KeplerPropagatorState{ };
        sample->UsePreForce();
    }

    UnlockControllers();
}

void RocketFlightSampleDataSystem::CapturePreForceOrbit()
{
    SCOPED_PROFILE(RocketFlightSampleDataSystem::CapturePreForceOrbit);
    LockControllers();

    ModuleAccessor<RocketManagerModule> rockets(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketFlightSampledDataModule> samples(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodies(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetaryBodySampledDataModule> bodySamples(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetGravityModule> gravities(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetAtmosphereModule> atmospheres(EEntityWorlds::STANDARD);

    foreachitem(rocket, rockets)
    {
        RocketFlightSampledDataModule* sample = SampleModule(samples, rocket);
        FillOrbit(sample->PreForce(), rocket, rigidbodies, bodySamples, gravities, atmospheres);

        // A rocket placed in the scene has no world velocity. The planet is already moving, so match it once
        // before drag, or the crosswind torques the stack.
        if (!rocket.HasMatchedSpawnVelocity() && sample->PreForce().FbParentPoseValid)
        {
            const vec3 parentVelocity = sample->PreForce().FParentVelocity;
            bool matched = true;
            for (u32 partIndex = 0; partIndex < rocket.ActivePartsSize(); ++partIndex)
            {
                const RigidbodyModule* partBody = rigidbodies[rocket.ActivePartId(partIndex)];
                if (partBody == nullptr || !Physics::SetBodyVelocity(partBody->BodyHandle(), parentVelocity))
                {
                    matched = false;
                    break;
                }
            }
            if (matched)
            {
                sample->PreForce().FVessel.FVelocity = parentVelocity;
                rocket.MarkSpawnVelocityMatched();
            }
        }
    }

    UnlockControllers();
}

void RocketFlightSampleDataSystem::CaptureKinematics()
{
    SCOPED_PROFILE(RocketFlightSampleDataSystem::CaptureKinematics);
    LockControllers();

    ModuleAccessor<RocketManagerModule> rockets(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketFlightSampledDataModule> samples(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodies(EEntityWorlds::STANDARD);

    foreachitem(rocket, rockets)
    {
        RocketFlightSampledDataModule* sample = SampleModule(samples, rocket);
        FillVessel(sample->PreForce().FVessel, rocket, rigidbodies);
        sample->UsePreForce();
    }

    UnlockControllers();
}

void RocketFlightSampleDataSystem::CapturePostPhysics()
{
    SCOPED_PROFILE(RocketFlightSampleDataSystem::CapturePostPhysics);
    LockControllers();

    ModuleAccessor<RocketManagerModule> rockets(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketFlightSampledDataModule> samples(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodies(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetaryBodySampledDataModule> bodySamples(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetGravityModule> gravities(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetAtmosphereModule> atmospheres(EEntityWorlds::STANDARD);

    foreachitem(rocket, rockets)
    {
        RocketFlightSampledDataModule* sample = SampleModule(samples, rocket);
        const RocketFlightPhaseSample& preForce = sample->PreForce();
        RocketFlightPhaseSample& postPhysics = sample->PostPhysics();

        FillVessel(postPhysics.FVessel, rocket, rigidbodies);
        FillRootOrientation(postPhysics, rocket, rigidbodies);
        postPhysics.FActiveEngines = preForce.FActiveEngines;
        postPhysics.FActiveEngineJoints = preForce.FActiveEngineJoints;
        postPhysics.FInertiaWorld = preForce.FInertiaWorld;
        postPhysics.FbInertiaValid = preForce.FbInertiaValid;
        FillOrbit(postPhysics, rocket, rigidbodies, bodySamples, gravities, atmospheres);
        sample->UsePostPhysics();
    }

    UnlockControllers();
}
} // namespace ECSEngine
