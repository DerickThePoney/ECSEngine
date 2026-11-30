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
} // namespace ECSEngine
