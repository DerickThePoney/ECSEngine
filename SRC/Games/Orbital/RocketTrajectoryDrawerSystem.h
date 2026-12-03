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

struct RocketFlightPhaseSample;

// Parent-relative position and velocity on the solid coast at `time`, including a sphere-of-influence change.
// The coast starts from the phase's Kepler capture.
bool PredictCoastRelativeMotion(const RocketFlightPhaseSample& phase, double time, vec3& outRelativePosition, vec3& outRelativeVelocity);
} // namespace ECSEngine
