#include "stdafx.h"

#include "PlanetOrbitDrawerSystem.h"

#include "Common/MemoryTracker.h"
#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "OrbitalPathFollowerModule.h"
#include "Physics/PhysicsAPI.h"
#include "PlanetOrbitDrawConfig.h"
#include "PlanetaryBodySampledDataModule.h"

namespace ECSEngine
{
PlanetOrbitDrawerSystem::PlanetOrbitDrawerSystem()
{
    RegisterDependency<OrbitalPathFollowerModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetaryBodySampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RigidbodyModule>(EEntityWorlds::STANDARD);
}

void PlanetOrbitDrawerSystem::Submit() const
{
    if (!FbVisible)
        return;

    SubmitTrajectoryPolylines(FOrbits);
}

void PlanetOrbitDrawerSystem::VirtualUpdate()
{
    SCOPED_PROFILE(PlanetOrbit_Update);

    ModuleSystem::VirtualUpdate();
    if (!FbVisible)
        return;

    {
        MemoryCategoryScope scope(MemoryCategory::Trajectory);
        RebuildLocalRingsIFN();
        PlaceRings();
    }
}

void PlanetOrbitDrawerSystem::RebuildLocalRingsIFN()
{
    if (!PlanetOrbitDrawConfig::HasInstance())
    {
        FCachedRings.clear();
        FOrbits.clear();
        return;
    }

    const u32 sampleCount = PlanetOrbitDrawConfig::Instance().SampleCount();
    if (sampleCount < 2)
    {
        FCachedRings.clear();
        FOrbits.clear();
        return;
    }

    ModuleAccessor<OrbitalPathFollowerModule> pathFollowerAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodyAccessor(EEntityWorlds::STANDARD);

    std::vector<CachedRing> current;
    current.reserve(pathFollowerAccessor.size());
    foreachitem(pathFollower, pathFollowerAccessor)
    {
        if (rigidbodyAccessor[pathFollower.ParentObject()] == nullptr)
            continue;

        CachedRing ring;
        ring.FFollowerId = pathFollower.UnitId();
        ring.FParentId = pathFollower.ParentObject();
        ring.FRadius = pathFollower.OrbitRadius();
        ring.FSampleCount = sampleCount;
        current.push_back(std::move(ring));
    }

    const bool bSameLayout = current.size() == FCachedRings.size();
    bool bReuse = bSameLayout;
    if (bReuse)
    {
        for (u32 i = 0; i < current.size(); ++i)
        {
            const CachedRing& cached = FCachedRings[i];
            const CachedRing& next = current[i];
            if (cached.FFollowerId != next.FFollowerId || cached.FParentId != next.FParentId || cached.FRadius != next.FRadius || cached.FSampleCount != next.FSampleCount)
            {
                bReuse = false;
                break;
            }
        }
    }
    if (bReuse)
        return;

    for (CachedRing& ring : current)
    {
        ring.FLocalPoints.resize(ring.FSampleCount);
        for (u32 i = 0; i < ring.FSampleCount; ++i)
        {
            const float theta = (float)i / (float)ring.FSampleCount * 2.f * Pi();
            ring.FLocalPoints[i] = ring.FRadius * vec3(Cos(theta), 0.f, Sin(theta));
        }
    }

    FCachedRings = std::move(current);
    FOrbits.assign(FCachedRings.size(), TrajectoryPolyline{ });
}

void PlanetOrbitDrawerSystem::PlaceRings()
{
    if (FCachedRings.empty())
    {
        FOrbits.clear();
        return;
    }

    const u32 color = PlanetOrbitDrawConfig::Instance().RingColorPacked();
    ModuleAccessor<PlanetaryBodySampledDataModule> bodySampleAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodyAccessor(EEntityWorlds::STANDARD);

    if (FOrbits.size() != FCachedRings.size())
        FOrbits.assign(FCachedRings.size(), TrajectoryPolyline{ });

    for (u32 ringIndex = 0; ringIndex < FCachedRings.size(); ++ringIndex)
    {
        CachedRing& cached = FCachedRings[ringIndex];
        vec3 parentPosition;
        const PlanetaryBodySampledDataModule* parentSample = bodySampleAccessor[cached.FParentId];
        if (parentSample != nullptr && parentSample->Sample().FbValid)
        {
            parentPosition = parentSample->Sample().FPosition;
        }
        else
        {
            const RigidbodyModule* parentBody = rigidbodyAccessor[cached.FParentId];
            if (parentBody == nullptr || !Physics::GetBodyPosition(parentBody->BodyHandle(), parentPosition))
                continue;
        }

        TrajectoryPolyline& orbit = FOrbits[ringIndex];
        if (cached.FbPlaced && cached.FParentPosition == parentPosition && cached.FColor == color && orbit.FPoints.size() == cached.FLocalPoints.size())
            continue;

        orbit.FPoints.resize(cached.FLocalPoints.size());
        for (u32 i = 0; i < cached.FLocalPoints.size(); ++i)
            orbit.FPoints[i] = parentPosition + cached.FLocalPoints[i];
        orbit.FColor = color;
        orbit.FbClosed = true;
        cached.FParentPosition = parentPosition;
        cached.FColor = color;
        cached.FbPlaced = true;
    }
}
} // namespace ECSEngine
