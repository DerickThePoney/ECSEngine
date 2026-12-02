#pragma once

#include "ECSCore/ModuleSystem.h"
#include "TrajectoryPolyline.h"

namespace ECSEngine
{
class RocketTrajectoryDrawerSystem : public ModuleSystem
{
public:
    RocketTrajectoryDrawerSystem();

    void SetVisible(bool bVisible) { FbVisible = bVisible; }
    void Submit() const;

    const std::vector<TrajectoryPolyline>& Polylines() const { return FPolylines; }

protected:
    void VirtualUpdate() override;

private:
    void Build();

    bool FbVisible = false;
    std::vector<TrajectoryPolyline> FPolylines;
};

class RocketManagerModule;

// Parent-relative position and velocity on the solid coast at `time`, including a sphere-of-influence change.
bool PredictCoastRelativeMotion(RocketManagerModule& rocket, double time, vec3& outRelativePosition, vec3& outRelativeVelocity);
} // namespace ECSEngine
