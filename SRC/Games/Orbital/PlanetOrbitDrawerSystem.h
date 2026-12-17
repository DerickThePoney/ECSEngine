#pragma once

#include "ECSCore/EntityId.h"
#include "ECSCore/ModuleSystem.h"
#include "TrajectoryPolyline.h"

namespace ECSEngine
{
class PlanetOrbitDrawerSystem : public ModuleSystem
{
public:
    PlanetOrbitDrawerSystem();

    void SetVisible(bool bVisible) { FbVisible = bVisible; }
    void Submit() const;

    const std::vector<TrajectoryPolyline>& Orbits() const { return FOrbits; }

protected:
    void VirtualUpdate() override;

private:
    struct CachedRing
    {
        EntityId FFollowerId;
        EntityId FParentId;
        float FRadius = 0.f;
        u32 FSampleCount = 0;
        vec3 FParentPosition = vec3(0.f);
        u32 FColor = 0;
        bool FbPlaced = false;
        std::vector<vec3> FLocalPoints;
    };

    void RebuildLocalRingsIFN();
    void PlaceRings();

    bool FbVisible = false;
    std::vector<CachedRing> FCachedRings;
    std::vector<TrajectoryPolyline> FOrbits;
};
} // namespace ECSEngine
