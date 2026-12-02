#pragma once

#include "ECSCore/ModuleSystem.h"

namespace ECSEngine
{
class RocketManeuverNodeSystem : public ModuleSystem
{
public:
    RocketManeuverNodeSystem();

protected:
    void VirtualUpdate() override;
};
} // namespace ECSEngine
