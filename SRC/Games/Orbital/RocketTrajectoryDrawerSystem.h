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
    // True when Render built these polylines on the previous frame. A hidden drawer clears them.
    bool BuiltOnPreviousFrame() const;

protected:
    void VirtualUpdate() override;

private:
    void Build();

    bool FbVisible = false;
    u32 FBuiltFrame = 0;
    std::vector<TrajectoryPolyline> FPolylines;
};

struct RocketFlightPhaseSample;

// Position on the solid coast at `time`. Dashed post-burn lines are skipped.
// The optional outputs are the sample finite-difference velocity, the leg parent, and the origin the points were drawn from.
bool FindCoastPosition(const std::vector<TrajectoryPolyline>& polylines,
      double time,
      vec3& outPosition,
      vec3* outVelocity = nullptr,
      EntityId* outParent = nullptr,
      vec3* outLegOrigin = nullptr);

// Parent-relative position and velocity on the solid coast at `time`, including a sphere-of-influence change.
// The coast starts from the phase's Kepler capture.
bool PredictCoastRelativeMotion(const RocketFlightPhaseSample& phase, double time, vec3& outRelativePosition, vec3& outRelativeVelocity);
} // namespace ECSEngine
