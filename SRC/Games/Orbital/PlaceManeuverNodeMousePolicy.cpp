#include "stdafx.h"

#include "PlaceManeuverNodeMousePolicy.h"

namespace ECSEngine
{
PlaceManeuverNodeMousePolicy::PlaceManeuverNodeMousePolicy()
{
    FPlaceNodeInputCommand.FMouseButton = MouseButtons::MOUSE_BUTTON_1;
    FPlaceNodeInputCommand.FInputType = EInputType::RELEASED;
}

void PlaceManeuverNodeMousePolicy::VirtualActivate()
{
    parent_type::VirtualActivate();
}

void PlaceManeuverNodeMousePolicy::VirtualUpdate()
{
    parent_type::VirtualUpdate();

    // 1- Camera ray + check against the polylines to verify if we are close + get position + time along the path.

    // 2- Draw ghost (debug to start with)

    // 3- Evaluate input command and send message with necessary data for the rocket manager to consume
}

void PlaceManeuverNodeMousePolicy::VirtualDeactivate()
{
    parent_type::VirtualDeactivate();
}

} // namespace ECSEngine
