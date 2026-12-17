#include "stdafx.h"

#include "PlanetOrbitalPathFollowingSystem.h"

#include "Common/TimeManager.h"
#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "OrbitalPathFollowerModule.h"
#include "Physics/PhysicsAPI.h"
#include "PlanetGravityModule.h"
#include "TimeWarpManager.h"

namespace ECSEngine
{
PlanetOrbitalPathFollowingSystem::PlanetOrbitalPathFollowingSystem()
{
    RegisterDependency<OrbitalPathFollowerModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetGravityModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RigidbodyModule>(EEntityWorlds::STANDARD);
}

void PlanetOrbitalPathFollowingSystem::VirtualUpdate()
{
    ModuleSystem::VirtualUpdate();

    const double DT = (double)TimeManager::GameplayDeltaTime();

    AdvanceBy(DT);
}

vec3 MeanMotionVelocity(const OrbitalPathFollowerModule& follower)
{
    const double angle = follower.MeanMotion() * follower.CurrentTime() + (double)follower.OrbitPhase();
    const float speed = float(follower.MeanMotion() * (double)follower.OrbitRadius());
    return speed * vec3(float(-Sin(angle)), 0.f, float(Cos(angle)));
}

void PlanetOrbitalPathFollowingSystem::AdvanceBy(const double DT)
{
    ModuleAccessor<OrbitalPathFollowerModule> pathFollowerAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetGravityModule> planetGravityAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodyAccessor(EEntityWorlds::STANDARD);

    foreachitem(pathFollower, pathFollowerAccessor)
    {
        PlanetGravityModule* planetGravity = planetGravityAccessor[pathFollower.UnitId()];
        if (planetGravity == nullptr)
        {
            continue;
        }

        double CurrentTime = pathFollower.CurrentTime();
        if (!pathFollower.Initialized())
        {
            PlanetGravityModule* parentPlanetGravity = planetGravityAccessor[pathFollower.ParentObject()];
            AssertRelease(parentPlanetGravity != nullptr);

            const float mu_parent = parentPlanetGravity->PlanetGravityConstant();
            const double n = sqrt((double)mu_parent / pow(((double)pathFollower.OrbitRadius()), 3));
            pathFollower.SetMeanMotion(n);
            pathFollower.SetInitialized();
        }
        else
        {
            CurrentTime += DT;
            pathFollower.SetCurrentTime(CurrentTime);
        }

        const double meanMotionDelta = pathFollower.MeanMotion() * CurrentTime;
        const double cosPart = Cos(meanMotionDelta + pathFollower.OrbitPhase());
        const double sinPart = Sin(meanMotionDelta + pathFollower.OrbitPhase());

        RigidbodyModule* parentBody = rigidbodyAccessor[pathFollower.ParentObject()];
        AssertRelease(parentBody != nullptr);

        vec3 ParentPosition;
        if (!Physics::GetBodyPosition(parentBody->BodyHandle(), ParentPosition))
        {
            AssertNotReached();
            continue;
        }

        vec3 NewPosition = ParentPosition + pathFollower.OrbitRadius() * vec3(cosPart, 0.f, sinPart);
        vec3 NewVelocity = float(pathFollower.MeanMotion() * pathFollower.OrbitRadius()) * vec3(-sinPart, 0.f, cosPart);

        RigidbodyModule* body = rigidbodyAccessor[pathFollower.UnitId()];
        AssertRelease(body != nullptr);

        Physics::SetBodyPosition(body->BodyHandle(), NewPosition);
        Physics::SetBodyVelocity(body->BodyHandle(), NewVelocity);
    }

    // Body velocity is the sum of this orbit and every ancestor orbit, up to the static sun.
    // Coast energy and the trajectory sample subtract this velocity.
    foreachitem(pathFollower, pathFollowerAccessor)
    {
        if (!pathFollower.Initialized())
            continue;

        if (planetGravityAccessor[pathFollower.UnitId()] == nullptr)
            continue;

        vec3 velocity = MeanMotionVelocity(pathFollower);
        EntityId ancestorId = pathFollower.ParentObject();
        for (int depth = 0; depth < 8 && ancestorId.Valid(); ++depth)
        {
            const OrbitalPathFollowerModule* const ancestor = pathFollowerAccessor[ancestorId];
            if (ancestor == nullptr || !ancestor->Initialized())
                break;

            velocity += MeanMotionVelocity(*ancestor);
            ancestorId = ancestor->ParentObject();
        }

        RigidbodyModule* body = rigidbodyAccessor[pathFollower.UnitId()];
        AssertRelease(body != nullptr);
        Physics::SetBodyVelocity(body->BodyHandle(), velocity);
    }
}

void PlanetOrbitalPathFollowingSystem::ExternalAdvanceBy(const double DT)
{
    LockControllers();
    AdvanceBy(DT);
    UnlockControllers();
}

} // namespace ECSEngine