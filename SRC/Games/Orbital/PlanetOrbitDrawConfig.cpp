#include "stdafx.h"

#include "PlanetOrbitDrawConfig.h"

#include "TrajectoryDrawConfigIO.h"

namespace ECSEngine
{
namespace
{
const std::string Filename = "Configuration\\PlanetOrbitDrawConfig.json";
}

void PlanetOrbitDrawConfig::Initialize()
{
    LoadDrawConfigOrWriteDefault(Filename, "PlanetOrbitDrawConfig", *this);
}

void PlanetOrbitDrawConfig::Save() const
{
    SaveDrawConfig(Filename, "PlanetOrbitDrawConfig", *this);
}

void PlanetOrbitDrawConfig::ClampValues()
{
    FSampleCount = Clamp(FSampleCount, 3u, 512u);
}
} // namespace ECSEngine
