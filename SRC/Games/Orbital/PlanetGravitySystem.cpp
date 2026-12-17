#include "stdafx.h"

#include "PlanetGravitySystem.h"

#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "OrbitalPathFollowerModule.h"
#include "Physics/PhysicsAPI.h"
#include "PlanetGravityModule.h"
#include "PlanetaryBodySampledDataModule.h"
#include "RocketFlightSampledDataModule.h"
#include "RocketManagerModule.h"

namespace ECSEngine
{
namespace PlanetGravityHelpers
{
vec3 ComputeGravityDueToPlanet(const vec3& pos, const vec3& planetPos, const float Mu)
{
    vec3 r = pos - planetPos;
    const float lr = Max(Length(r), 1.f);
    const float lr_3 = lr * lr * lr;
    return Invert(Mu * r / lr_3);
}

// Kinematic orbits accelerate as -n^2 * offset. Sum that for the current parent and every ancestor that still orbits, up to the static sun.
vec3 ComputeParentChainSpeedTerm(EntityId bodyId,
      vec3 bodyPosition,
      ModuleAccessor<OrbitalPathFollowerModule>& orbitFollowerAccessor,
      ModuleAccessor<PlanetaryBodySampledDataModule>& bodySampleAccessor,
      ModuleAccessor<RigidbodyModule>& rigidbodyAccessor)
{
    vec3 term(0.f);
    for (int depth = 0; depth < 8; ++depth)
    {
        const OrbitalPathFollowerModule* const follower = orbitFollowerAccessor[bodyId];
        if (follower == nullptr)
            return term;

        const EntityId parentId = follower->ParentObject();
        AssertRelease(parentId.Valid());

        const PlanetaryBodySampledDataModule* const parentSample = bodySampleAccessor[parentId];
        AssertRelease(parentSample != nullptr);

        vec3 parentPosition;
        if (parentSample->Sample().FbValid)
        {
            parentPosition = parentSample->Sample().FPosition;
        }
        else
        {
            const RigidbodyModule* const parentBody = rigidbodyAccessor[parentId];
            AssertRelease(parentBody != nullptr);
            const bool hasCenter = Physics::GetBodyCenterOfMass(parentBody->BodyHandle(), parentPosition);
            AssertRelease(hasCenter);
        }

        const float meanMotion = float(follower->MeanMotion());
        term -= (meanMotion * meanMotion) * (bodyPosition - parentPosition);

        bodyId = parentId;
        bodyPosition = parentPosition;
    }

    AssertNotReached();
    return term;
}

bool ApplyGravityOnActiveGroup(ModuleAccessor<RigidbodyModule>& rigidbodyAccessor,
      RocketManagerModule* rocket,
      const RocketGroupSample& vessel,
      const vec3& planetPos,
      const vec3& planetSpeedGravityTerm,
      const float Mu)
{
    if (!vessel.FbValid)
        return false;

    vec3 gravityAcceleration = ComputeGravityDueToPlanet(vessel.FPosition, planetPos, Mu);

    // Hackos
    rocket->SetLastTurnGravity(gravityAcceleration);

    // apply additional gravity term
    gravityAcceleration += planetSpeedGravityTerm;

    rocket->ApplyForceToAllActiveBodies(rigidbodyAccessor, gravityAcceleration, true);
    return true;
}
} // namespace PlanetGravityHelpers

void PlanetGravitySystem::VirtualInit()
{
    ModuleSystem::VirtualInit();

    RegisterDependency<RigidbodyModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetGravityModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RocketManagerModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RocketFlightSampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetaryBodySampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<OrbitalPathFollowerModule>(EEntityWorlds::STANDARD);
}

void PlanetGravitySystem::VirtualUpdate()
{
    ModuleSystem::VirtualUpdate();

    ModuleAccessor<RocketManagerModule> rocketManagerAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketFlightSampledDataModule> sampleAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodyAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetGravityModule> planetGravityAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetaryBodySampledDataModule> bodySampleAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<OrbitalPathFollowerModule> orbitFollowerAccessor(EEntityWorlds::STANDARD);

    foreachitem(rocket, rocketManagerAccessor)
    {
        const RocketFlightSampledDataModule* sample = sampleAccessor[rocket.UnitId()];
        AssertRelease(sample != nullptr);
        const RocketFlightPhaseSample& phase = sample->PreForce();
        if (!phase.FbParentPoseValid)
            continue;

        const PlanetGravityModule* planetGravity = planetGravityAccessor[phase.FParentId];
        AssertRelease(planetGravity);

        const vec3 planetSpeedGravityTerm = PlanetGravityHelpers::ComputeParentChainSpeedTerm(
              phase.FParentId, phase.FParentPosition, orbitFollowerAccessor, bodySampleAccessor, rigidbodyAccessor);

        PlanetGravityHelpers::ApplyGravityOnActiveGroup(
              rigidbodyAccessor, &rocket, phase.FVessel, phase.FParentPosition, planetSpeedGravityTerm, planetGravity->PlanetGravityConstant());
    }
}
} // namespace ECSEngine
