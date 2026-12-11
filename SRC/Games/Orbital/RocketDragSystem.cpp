#include "stdafx.h"

#include "RocketDragSystem.h"

#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "Physics/PhysicsAPI.h"
#include "PlanetAtmosphereModule.h"
#include "PlanetGravityModule.h"
#include "RocketDrag.h"
#include "RocketFlightSampledDataModule.h"
#include "RocketManagerModule.h"
#include "RocketPartAeroModule.h"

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

void AppendPart(ModuleAccessor<RigidbodyModule>& rigidbodyAccessor,
      ModuleAccessor<RocketPartAeroModule>& rocketPartAeroAccessor,
      const EntityId& partId,
      std::vector<RocketDrag::Part>& parts)
{
    const RocketPartAeroModule* partAero = rocketPartAeroAccessor[partId];
    if (partAero == nullptr)
        return;

    const RigidbodyModule* body = rigidbodyAccessor[partId];
    AssertRelease(body != nullptr);

    quat bodyOrientation;
    const bool bBodyOrientation = Physics::GetBodyOrientation(body->BodyHandle(), bodyOrientation);
    AssertRelease(bBodyOrientation);

    vec3 partCom;
    const bool bBodyCom = Physics::GetBodyCenterOfMass(body->BodyHandle(), partCom);
    AssertRelease(bBodyCom);

    const mat4 rotation = (mat4)bodyOrientation;
    RocketDrag::Part part;
    part.FNose = rotation.Column(1).xyz();
    part.FCenterOfPressure = partCom + (rotation * vec4::MakeHomogeneousDirectionVec4(partAero->CenterOfPressureOffset())).xyz();
    part.FAxialArea = partAero->AxialDragArea();
    part.FBroadsideArea = partAero->BroadsideDragArea();
    parts.push_back(part);
}

bool ComputeDragForActiveBodies(ModuleAccessor<RigidbodyModule>& rigidbodyAccessor,
      ModuleAccessor<RocketPartAeroModule>& rocketPartAeroAccessor,
      const RocketManagerModule& rocketManager,
      const RocketFlightPhaseSample& phase)
{
    if (!phase.FVessel.FbValid || !phase.FbParentPoseValid || phase.FDensity < 1e-6f)
        return false;

    float q = 0.f;
    vec3 vHat;
    if (!ComputeDynamicPressureAndVHat(phase.FDensity, phase.FVessel.FVelocity, phase.FParentVelocity, q, vHat))
        return false;

    std::vector<RocketDrag::Part> parts;
    parts.reserve(rocketManager.ActivePartsSize());
    forrange(i, 0, rocketManager.ActivePartsSize())
        AppendPart(rigidbodyAccessor, rocketPartAeroAccessor, rocketManager.ActivePartId(i), parts);

    const RocketDrag::ForceAndMoment drag = RocketDrag::Sum(parts.data(), (int)parts.size(), q, vHat, phase.FVessel.FPosition);
    rocketManager.ApplyForceToAllActiveBodies(rigidbodyAccessor, drag.FForce / phase.FVessel.FMass, true);

    const RigidbodyModule* rootBody = rigidbodyAccessor[rocketManager.RootId()];
    AssertRelease(rootBody != nullptr);
    Physics::AddTorqueToBody(rootBody->BodyHandle(), drag.FTorque);

    return true;
}

bool ComputeDragForDebris(ModuleAccessor<RigidbodyModule>& rigidbodyAccessor,
      ModuleAccessor<RocketPartAeroModule>& rocketPartAeroAccessor,
      const RocketManagerModule& rocketManager,
      const PlanetAtmosphereModule* atmosphereModule,
      const RocketFlightPhaseSample& phase,
      const std::vector<RocketGroupSample>& debris,
      const float planetRadius)
{
    AssertRelease(debris.size() == rocketManager.DebrisCount());
    if (!phase.FbParentPoseValid)
        return false;

    forrange(debrisIndex, 0, rocketManager.DebrisCount())
    {
        const RocketGroupSample& group = debris[debrisIndex];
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

        const EntityId RootId = rocketManager.RootIdForDebrisIndex(debrisIndex);
        std::vector<RocketDrag::Part> parts;
        parts.reserve(rocketManager.DebrisPartSize(debrisIndex));
        forrange(i, 0, rocketManager.DebrisPartSize(debrisIndex))
            AppendPart(rigidbodyAccessor, rocketPartAeroAccessor, rocketManager.DebrisPartId(debrisIndex, i), parts);

        const RocketDrag::ForceAndMoment drag = RocketDrag::Sum(parts.data(), (int)parts.size(), q, vHat, group.FPosition);
        rocketManager.ApplyForceToAllBodiesInDebrisIndex(rigidbodyAccessor, debrisIndex, drag.FForce / group.FMass, true);

        const RigidbodyModule* rootBody = rigidbodyAccessor[RootId];
        AssertRelease(rootBody != nullptr);
        Physics::AddTorqueToBody(rootBody->BodyHandle(), drag.FTorque);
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
    RegisterDependency<RocketPartAeroModule>(EEntityWorlds::STANDARD);
}

void RocketDragSystem::VirtualUpdate()
{
    ModuleSystem::VirtualUpdate();

    ModuleAccessor<RocketManagerModule> rocketManagerAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketFlightSampledDataModule> sampleAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodyAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetAtmosphereModule> atmosphereAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetGravityModule> planetGravityAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketPartAeroModule> rocketPartAeroAccessor(EEntityWorlds::STANDARD);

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

        RocketDragHelpers::ComputeDragForActiveBodies(rigidbodyAccessor, rocketPartAeroAccessor, rocketManager, phase);
        RocketDragHelpers::ComputeDragForDebris(rigidbodyAccessor, rocketPartAeroAccessor, rocketManager, atmosphereModule, phase, sample->Debris(), gravityModule->PlanetRadius());
    }
}
} // namespace ECSEngine
