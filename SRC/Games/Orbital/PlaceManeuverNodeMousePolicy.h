#pragma once
#include "Common/InputCommands.h"
#include "Common/MousePolicy.h"

namespace ECSEngine
{
class PlaceManeuverNodeMousePolicy : public IMousePolicy
{
    MOUSE_POLICY_HEADER(PlaceManeuverNodeMousePolicy, IMousePolicy, MousePolicyType::PLACE_MANEUVER_NODE);

public:
    PlaceManeuverNodeMousePolicy() = default;

protected:
    void VirtualActivate() override;
    void VirtualUpdate() override;
    void VirtualDeactivate() override;

private:
    MouseButtonCommand FPlaceNodeInputCommand;
};
} // namespace ECSEngine
