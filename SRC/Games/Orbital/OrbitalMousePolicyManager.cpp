#include "stdafx.h"

#include "OrbitalMousePolicyManager.h"

#include "ECSGameplay_Common/DefaultMousePolicy.h"
#include "PlaceManeuverNodeMousePolicy.h"

namespace ECSEngine
{

void OrbitalMousePolicyManager::VirtualInitialise()
{
    parent_type::VirtualInitialise();

    AddMousePolicy(std::unique_ptr<IMousePolicy>(new PlaceManeuverNodeMousePolicy()));
    IMousePolicy* defaultPolicy = AddMousePolicy(std::unique_ptr<IMousePolicy>(new DefaultMousePolicy()));
    defaultPolicy->Activate();
}

} // namespace ECSEngine
