#pragma once
#include "ECSCore/ModuleSystem.h"

namespace ECSEngine
{
class PlanetaryBodySampleDataSystem : public ModuleSystem
{
public:
    PlanetaryBodySampleDataSystem();

protected:
    void VirtualUpdate() override;
};
} // namespace ECSEngine
