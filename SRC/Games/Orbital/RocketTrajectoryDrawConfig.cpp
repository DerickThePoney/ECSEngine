#include "stdafx.h"

#include "RocketTrajectoryDrawConfig.h"

#include "TrajectoryDrawConfigIO.h"

namespace ECSEngine
{
namespace
{
const std::string Filename = "Configuration\\RocketTrajectoryDrawConfig.json";
}

void RocketTrajectoryDrawConfig::Initialize()
{
    LoadDrawConfigOrWriteDefault(Filename, "RocketTrajectoryDrawConfig", *this);
}

void RocketTrajectoryDrawConfig::Save() const
{
    SaveDrawConfig(Filename, "RocketTrajectoryDrawConfig", *this);
}

void RocketTrajectoryDrawConfig::ClampValues()
{
    FSampleCount = Clamp(FSampleCount, 3u, 512u);
    FHyperbolaTimeCap = Max(FHyperbolaTimeCap, 1.f);
    FBurnVectorScale = Max(FBurnVectorScale, 0.f);
    FMarkerSize = Max(FMarkerSize, 0.f);
    FNodeCircleRadiusFraction = Clamp(FNodeCircleRadiusFraction, 0.001f, 0.25f);
    FBurnStartCircleRadiusFraction = Clamp(FBurnStartCircleRadiusFraction, 0.001f, 0.25f);
}
} // namespace ECSEngine
