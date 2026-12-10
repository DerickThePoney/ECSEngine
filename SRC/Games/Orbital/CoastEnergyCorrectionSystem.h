#pragma once
#include "ECSCore/ModuleSystem.h"

namespace ECSEngine
{
class CoastEnergyCorrectionSystem : public ModuleSystem
{
public:
    CoastEnergyCorrectionSystem();

protected:
    void VirtualUpdate() override;
};
} // namespace ECSEngine
