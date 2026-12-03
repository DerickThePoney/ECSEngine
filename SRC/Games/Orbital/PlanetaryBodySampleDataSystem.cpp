#include "stdafx.h"

#include "PlanetaryBodySampleDataSystem.h"

#include "Common/Profiling.h"
#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "Physics/PhysicsAPI.h"
#include "PlanetaryBodySampledDataModule.h"

namespace ECSEngine
{
PlanetaryBodySampleDataSystem::PlanetaryBodySampleDataSystem()
{
    RegisterDependency<PlanetaryBodySampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RigidbodyModule>(EEntityWorlds::STANDARD);
}

void PlanetaryBodySampleDataSystem::VirtualUpdate()
{
    ModuleSystem::VirtualUpdate();
    SCOPED_PROFILE(PlanetaryBodySampleDataSystem::VirtualUpdate);

    ModuleAccessor<PlanetaryBodySampledDataModule> samples(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodies(EEntityWorlds::STANDARD);

    foreachitem(sample, samples)
    {
        PlanetaryBodySample& body = sample.Sample();
        body.FPosition = vec3(0.f);
        body.FVelocity = vec3(0.f);
        body.FbValid = false;

        const RigidbodyModule* rigidbody = rigidbodies[sample.UnitId()];
        AssertRelease(rigidbody != nullptr);

        vec3 position;
        vec3 velocity;
        if (!Physics::GetBodyCenterOfMass(rigidbody->BodyHandle(), position) || !Physics::GetBodyVelocity(rigidbody->BodyHandle(), velocity))
            continue;

        body.FPosition = position;
        body.FVelocity = velocity;
        body.FbValid = true;
    }
}
} // namespace ECSEngine
