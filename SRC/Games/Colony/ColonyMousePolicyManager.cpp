#include "stdafx.h"

#include "ColonyMousePolicyManager.h"

#include "ECSGameplay_Common/DefaultMousePolicy.h"
#include "PlaceBuildingMousePolicy.h"

namespace ECSEngine
{

void ColonyMousePolicyManager::VirtualInitialise()
{
    parent_type::VirtualInitialise();

    AddMousePolicy(std::unique_ptr<IMousePolicy>(new PlaceBuildingMousePolicy()));
    IMousePolicy* defaultPolicy = AddMousePolicy(std::unique_ptr<IMousePolicy>(new DefaultMousePolicy()));
    defaultPolicy->Activate();
}

} // namespace ECSEngine
