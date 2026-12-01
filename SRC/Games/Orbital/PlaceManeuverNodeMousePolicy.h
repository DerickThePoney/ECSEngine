#pragma once
#include "Common/InputCommands.h"
#include "Common/MousePolicy.h"

namespace ECSEngine
{
namespace Rendering
{
class DrawCommandBuffer;
class MaterialInstanceHandle;
} // namespace Rendering

class RocketTrajectoryDrawerSystem;

class PlaceManeuverNodeMousePolicy : public IMousePolicy
{
    MOUSE_POLICY_HEADER(PlaceManeuverNodeMousePolicy, IMousePolicy, MousePolicyType::PLACE_MANEUVER_NODE);

public:
    PlaceManeuverNodeMousePolicy();

    void SetTrajectoryDrawer(const RocketTrajectoryDrawerSystem* parDrawer) { FTrajectoryDrawer = parDrawer; }

    bool HasPathHover() const { return FbHasPathHover; }
    const vec3& PathHoverPosition() const { return FPathHoverPosition; }
    double PathHoverTime() const { return FPathHoverTime; }

    void DrawDebug(Rendering::DrawCommandBuffer* buffer, const Rendering::MaterialInstanceHandle& material) const;

protected:
    void VirtualActivate() override;
    void VirtualUpdate() override;
    void VirtualDeactivate() override;

private:
    const RocketTrajectoryDrawerSystem* FTrajectoryDrawer = nullptr;

    MouseButtonCommand FPlaceNodeInputCommand;

    bool FbHasPathHover = false;
    vec3 FPathHoverPosition = vec3(0.f);
    double FPathHoverTime = 0.0;
};
} // namespace ECSEngine
