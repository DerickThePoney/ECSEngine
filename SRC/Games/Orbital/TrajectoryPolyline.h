#pragma once

#include "Math/Vector.h"

#include <vector>

namespace ECSEngine
{
struct TrajectoryPolyline
{
    std::vector<vec3> FPoints;
    std::vector<double> FTimes;
    u32 FColor = 0;
    bool FbClosed = false;
    // Screen-space dashes. The post-burn prediction sets this, and dashed lines are not a click target.
    bool FbDashed = false;
};

void SubmitTrajectoryPolylines(const std::vector<TrajectoryPolyline>& polylines);
} // namespace ECSEngine
