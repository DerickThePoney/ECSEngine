#pragma once
#include "Common/Singleton.h"
#include "ECSGameplay_Common/MousePolicyManager.h"

namespace ECSEngine
{
class ColonyMousePolicyManager : public MousePolicyManager, public Singleton<ColonyMousePolicyManager>
{
    using parent_type = MousePolicyManager;

protected:
    void VirtualInitialise() override;
};
} // namespace ECSEngine
