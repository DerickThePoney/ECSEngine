#include "stdafx.h"

#include "RocketDragSystem.h"

#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "Physics/PhysicsAPI.h"
#include "PlanetAtmosphereModule.h"
#include "PlanetGravityModule.h"
#include "RocketFlightSampledDataModule.h"
#include "RocketManagerModule.h"

namespace ECSEngine
{
namespace RocketDragHelpers
{
bool ComputeDynamicPressureAndVHat(const float rho, const vec3& rocketVel, const vec3& planetVel, float& outQ, vec3& outVHat)
{
    // Compute relative speed
    const vec3 vRel = rocketVel - planetVel;
    const float speedSq = LengthSq(vRel);

    // below a speed of 0.5, there's no effect of atmosphere.
    if (speedSq < 0.25f)
        return false;

    outQ = 0.5f * rho * speedSq; // dynamic pressure

    const float speed = sqrt(speedSq);
    outVHat = vRel / speed;
    return true;
}

void ComputeNoseOrientation(ModuleAccessor<RigidbodyModule>& rigidbodyAccessor, const EntityId& RootToUse, vec3& OutNoseDirection)
{
    const RigidbodyModule* rootBody = rigidbodyAccessor[RootToUse];
    AssertRelease(rootBody != nullptr);

    quat bodyOrientation;
    bool bBodyOrientation = Physics::GetBodyOrientation(rootBody->BodyHandle(), bodyOrientation);
    AssertRelease(bBodyOrientation);

    // get the nose direction
    OutNoseDirection = ((mat4)bodyOrientation).Column(1).xyz();
}

void ComputeDragAccelerationAndWeathercockTorque(const RocketManagerModule& rocketManager,
      const float q,
      const vec3& Nose,
      const vec3& vHat,
      const float mass,
      vec3& OutDrag,
      vec3& OutWeathercock)
{
    // computing actual drag
    const float Alignment = Min(1.f, fabs(Dot(Nose, vHat)));
    const float presentedArea = rocketManager.AxialDragArea() * Alignment + rocketManager.BroadsideDragArea() * sqrt(1.f - Alignment * Alignment);

    const vec3 DragForce = -q * presentedArea * vHat;

    // Computing drag accelleration and apply
    OutDrag = DragForce / mass;

    // Compute weathercock
    OutWeathercock = rocketManager.Weathercock() * q * presentedArea * Cross(Nose, vHat);
}

bool ComputeDragForActiveBodies(ModuleAccessor<RigidbodyModule>& rigidbodyAccessor,
      const RocketManagerModule& rocketManager,
      const RocketFlightPhaseSample& phase)
{
    if (!phase.FVessel.FbValid || !phase.FbParentPoseValid || phase.FDensity < 1e-6f)
        return false;

    float q = 0.f;
    vec3 vHat;
    if (!ComputeDynamicPressureAndVHat(phase.FDensity, phase.FVessel.FVelocity, phase.FParentVelocity, q, vHat))
        return false;

    const vec3 Nose = ((mat4)phase.FRootOrientation).Column(1).xyz();

    vec3 DragAcceleration, WeathercockTorque;
    ComputeDragAccelerationAndWeathercockTorque(rocketManager, q, Nose, vHat, phase.FVessel.FMass, DragAcceleration, WeathercockTorque);

    rocketManager.ApplyForceToAllActiveBodies(rigidbodyAccessor, DragAcceleration, true);

    const RigidbodyModule* rootBody = rigidbodyAccessor[rocketManager.RootId()];
    AssertRelease(rootBody != nullptr);
    Physics::AddTorqueToBody(rootBody->BodyHandle(), WeathercockTorque);

    return true;
}

bool ComputeDragForDebris(ModuleAccessor<RigidbodyModule>& rigidbodyAccessor,
      const RocketManagerModule& rocketManager,
      const PlanetAtmosphereModule* atmosphereModule,
      const RocketFlightPhaseSample& phase,
      const std::vector<RocketGroupSample>& debris,
      const float planetRadius)
{
    AssertRelease(debris.size() == rocketManager.DebrisCount());
    if (!phase.FbParentPoseValid)
        return false;

    forrange(i, 0, rocketManager.DebrisCount())
    {
        const RocketGroupSample& group = debris[i];
        if (!group.FbValid)
            continue;

        const float Altitude = Max(0.f, Length(group.FPosition - phase.FParentPosition) - planetRadius);
        const float rho = atmosphereModule->DensityAt(Altitude);
        if (rho < 1e-6f)
            continue;

        float q = 0.f;
        vec3 vHat;
        if (!ComputeDynamicPressureAndVHat(rho, group.FVelocity, phase.FParentVelocity, q, vHat))
            continue;

        const EntityId RootId = rocketManager.RootIdForDebrisIndex(i);
        vec3 Nose;
        ComputeNoseOrientation(rigidbodyAccessor, RootId, Nose);

        vec3 DragAcceleration, WeathercockTorque;
        ComputeDragAccelerationAndWeathercockTorque(rocketManager, q, Nose, vHat, group.FMass, DragAcceleration, WeathercockTorque);

        rocketManager.ApplyForceToAllBodiesInDebrisIndex(rigidbodyAccessor, i, DragAcceleration, true);

        const RigidbodyModule* rootBody = rigidbodyAccessor[RootId];
        AssertRelease(rootBody != nullptr);
        Physics::AddTorqueToBody(rootBody->BodyHandle(), WeathercockTorque);
    }

    return true;
}
} // namespace RocketDragHelpers

RocketDragSystem::RocketDragSystem()
{
    RegisterDependency<RocketManagerModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RocketFlightSampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RigidbodyModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetAtmosphereModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetGravityModule>(EEntityWorlds::STANDARD);
}

void RocketDragSystem::VirtualUpdate()
{
    ModuleSystem::VirtualUpdate();

    ModuleAccessor<RocketManagerModule> rocketManagerAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketFlightSampledDataModule> sampleAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodyAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetAtmosphereModule> atmosphereAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetGravityModule> planetGravityAccessor(EEntityWorlds::STANDARD);

    AssertRelease(rocketManagerAccessor.size() <= 1);
    foreachitemconst(rocketManager, rocketManagerAccessor)
    {
        const RocketFlightSampledDataModule* sample = sampleAccessor[rocketManager.UnitId()];
        AssertRelease(sample != nullptr);
        const RocketFlightPhaseSample& phase = sample->PreForce();
        if (!phase.FParentId.Valid())
            continue;

        const PlanetAtmosphereModule* atmosphereModule = atmosphereAccessor[phase.FParentId];
        if (atmosphereModule == nullptr)
            continue;

        const PlanetGravityModule* gravityModule = planetGravityAccessor[phase.FParentId];
        AssertRelease(gravityModule != nullptr);

        RocketDragHelpers::ComputeDragForActiveBodies(rigidbodyAccessor, rocketManager, phase);
        RocketDragHelpers::ComputeDragForDebris(rigidbodyAccessor, rocketManager, atmosphereModule, phase, sample->Debris(), gravityModule->PlanetRadius());
    }
}
} // namespace ECSEngine
