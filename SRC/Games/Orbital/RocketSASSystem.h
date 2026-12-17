#pragma once

#include "ECSCore\ModuleSystem.h"

namespace ECSEngine
{
class RocketTrajectoryDrawerSystem;

class RocketSASSystem : public ModuleSystem
{
public:
    RocketSASSystem();

    void SetTrajectoryDrawer(RocketTrajectoryDrawerSystem* drawer) { FTrajectoryDrawer = drawer; }

protected:
    void VirtualUpdate() override;

private:
    RocketTrajectoryDrawerSystem* FTrajectoryDrawer = nullptr;
};
} // namespace ECSEngine