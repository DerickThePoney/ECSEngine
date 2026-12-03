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

bool ApplyGravityOnDebris(ModuleAccessor<RigidbodyModule>& rigidbodyAccessor,
      RocketManagerModule* rocket,
      const std::vector<RocketGroupSample>& debris,
      const vec3& planetPos,
      const vec3& planetSpeedGravityTerm,
      const float Mu)
{
    AssertRelease(debris.size() == rocket->DebrisCount());
    forrange(i, 0, rocket->DebrisCount())
    {
        if (!debris[i].FbValid)
            continue;

        vec3 gravityAcceleration = ComputeGravityDueToPlanet(debris[i].FPosition, planetPos, Mu) + planetSpeedGravityTerm;

        rocket->ApplyForceToAllBodiesInDebrisIndex(rigidbodyAccessor, i, gravityAcceleration, true);
    }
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

        const OrbitalPathFollowerModule* const orbitFollowerModule = orbitFollowerAccessor[phase.FParentId];
        vec3 planetSpeedGravityTerm;
        if (orbitFollowerModule != nullptr)
        {
            EntityId ParentPlanet = orbitFollowerModule->ParentObject();
            AssertRelease(ParentPlanet.Valid());

            const PlanetaryBodySampledDataModule* parentPlanetSample = bodySampleAccessor[ParentPlanet];
            AssertRelease(parentPlanetSample != nullptr);

            vec3 parentPlanetPosition;
            if (parentPlanetSample->Sample().FbValid)
            {
                parentPlanetPosition = parentPlanetSample->Sample().FPosition;
            }
            else
            {
                const RigidbodyModule* const parentPlanetRB = rigidbodyAccessor[ParentPlanet];
                AssertRelease(parentPlanetRB != nullptr);
                const bool hasPlanetCenter = Physics::GetBodyCenterOfMass(parentPlanetRB->BodyHandle(), parentPlanetPosition);
                AssertRelease(hasPlanetCenter);
            }

            vec3 Offset = phase.FParentPosition - parentPlanetPosition;
            planetSpeedGravityTerm -= float(orbitFollowerModule->MeanMotion() * orbitFollowerModule->MeanMotion()) * Offset;
        }

        PlanetGravityHelpers::ApplyGravityOnActiveGroup(rigidbodyAccessor, &rocket, phase.FVessel, phase.FParentPosition, planetSpeedGravityTerm, planetGravity->PlanetGravityConstant());
        PlanetGravityHelpers::ApplyGravityOnDebris(rigidbodyAccessor, &rocket, sample->Debris(), phase.FParentPosition, planetSpeedGravityTerm, planetGravity->PlanetGravityConstant());
    }
}
} // namespace ECSEngine
