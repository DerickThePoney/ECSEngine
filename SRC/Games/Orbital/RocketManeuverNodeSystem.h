#pragma once

#include "ECSCore/ModuleSystem.h"
#include "TrajectoryPolyline.h"

namespace ECSEngine
{
namespace Rendering
{
class DrawCommandBuffer;
class MaterialInstanceHandle;
} // namespace Rendering

class RocketManeuverNodeSystem : public ModuleSystem
{
public:
    RocketManeuverNodeSystem();

    // Temporary spheres on the coast. The camera-facing node circles replace these later.
    void DrawDebug(Rendering::DrawCommandBuffer* buffer, const Rendering::MaterialInstanceHandle& material, const std::vector<TrajectoryPolyline>& polylines);

protected:
    void VirtualUpdate() override;
};
} // namespace ECSEngine
