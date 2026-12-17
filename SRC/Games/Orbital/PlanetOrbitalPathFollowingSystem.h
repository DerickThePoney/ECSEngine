#pragma once
#include "ECSCore/ModuleSystem.h"

namespace ECSEngine
{
class PlanetOrbitalPathFollowingSystem : public ModuleSystem
{
public:
    PlanetOrbitalPathFollowingSystem();

    void ExternalAdvanceBy(const double DT);

protected:
    void VirtualUpdate() override;

    void AdvanceBy(const double DT);
};
} // namespace ECSEngine