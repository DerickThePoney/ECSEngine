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

void ComputeDragAccelerationAndWeathercockTorque(const RocketPartAeroModule& partAero,
      const float q,
      const vec3& Nose,
      const vec3& vHat,
      const vec3& CenterOfPressure,
      const vec3& GroupCOM,
      vec3& OutDrag,
      vec3& OutWeathercock)
{
    // computing actual drag
    const float Alignment = Min(1.f, fabs(Dot(Nose, vHat)));
    const float presentedArea = partAero.AxialDragArea() * Alignment + partAero.BroadsideDragArea() * sqrt(1.f - Alignment * Alignment);

    const vec3 DragForce = -q * presentedArea * vHat;

    // Computing drag accelleration and apply
    OutDrag = DragForce;

    // Compute weathercock
    OutWeathercock = Cross(CenterOfPressure - GroupCOM, DragForce);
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

    vec3 DragAcceleration, WeathercockTorque;
    forrange(i, 0, rocketManager.ActivePartsSize())
    {
        const EntityId& partId = rocketManager.ActivePartId(i);

        // Extract Drag info
        const RocketPartAeroModule* partAeroModule = rocketPartAeroAccessor[partId];
        if (partAeroModule == nullptr)
            continue;

        // Compute Nose Dir and Center of pressure
        const RigidbodyModule* rootBody = rigidbodyAccessor[partId];
        AssertRelease(rootBody != nullptr);

        quat bodyOrientation;
        bool bBodyOrientation = Physics::GetBodyOrientation(rootBody->BodyHandle(), bodyOrientation);
        AssertRelease(bBodyOrientation);

        vec3 partCom;
        bool bBodyCom = Physics::GetBodyCenterOfMass(rootBody->BodyHandle(), partCom);
        AssertRelease(bBodyCom);

        // Center of pressure
        const vec3 cop = partCom + ((mat4)bodyOrientation * vec4::MakeHomogeneousDirectionVec4(partAeroModule->CenterOfPressureOffset())).xyz();

        // get the nose direction
        const vec3 partNose = ((mat4)bodyOrientation).Column(1).xyz();

        // Compute Part acceleration and weathercock torque
        vec3 partDragAcceleration, partWeathercockTorque;
        ComputeDragAccelerationAndWeathercockTorque(*partAeroModule, q, partNose, vHat, cop, phase.FVessel.FPosition, partDragAcceleration, partWeathercockTorque);

        DragAcceleration += partDragAcceleration;
        WeathercockTorque += partWeathercockTorque;
    }

    rocketManager.ApplyForceToAllActiveBodies(rigidbodyAccessor, DragAcceleration / phase.FVessel.FMass, true);

    const RigidbodyModule* rootBody = rigidbodyAccessor[rocketManager.RootId()];
    AssertRelease(rootBody != nullptr);
    Physics::AddTorqueToBody(rootBody->BodyHandle(), WeathercockTorque);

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
        vec3 DragAcceleration, WeathercockTorque;
        forrange(i, 0, rocketManager.DebrisPartSize(debrisIndex))
        {
            const EntityId& partId = rocketManager.DebrisPartId(debrisIndex, i);

            // Extract Drag info
            const RocketPartAeroModule* partAeroModule = rocketPartAeroAccessor[partId];
            if (partAeroModule == nullptr)
                continue;

            // Compute Nose Dir and Center of pressure
            const RigidbodyModule* rootBody = rigidbodyAccessor[partId];
            AssertRelease(rootBody != nullptr);

            quat bodyOrientation;
            bool bBodyOrientation = Physics::GetBodyOrientation(rootBody->BodyHandle(), bodyOrientation);
            AssertRelease(bBodyOrientation);

            vec3 partCom;
            bool bBodyCom = Physics::GetBodyCenterOfMass(rootBody->BodyHandle(), partCom);
            AssertRelease(bBodyCom);

            // Center of pressure
            const vec3 cop = partCom + ((mat4)bodyOrientation * vec4::MakeHomogeneousDirectionVec4(partAeroModule->CenterOfPressureOffset())).xyz();

            // get the nose direction
            const vec3 partNose = ((mat4)bodyOrientation).Column(1).xyz();

            // Compute Part acceleration and weathercock torque
            vec3 partDragAcceleration, partWeathercockTorque;
            ComputeDragAccelerationAndWeathercockTorque(*partAeroModule, q, partNose, vHat, cop, group.FPosition, partDragAcceleration, partWeathercockTorque);

            DragAcceleration += partDragAcceleration;
            WeathercockTorque += partWeathercockTorque;
        }

        rocketManager.ApplyForceToAllBodiesInDebrisIndex(rigidbodyAccessor, debrisIndex, DragAcceleration / group.FMass, true);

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
