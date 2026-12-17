#pragma once
#include "Common/Singleton.h"
#include "ECSGameplay_Common/MousePolicyManager.h"

namespace ECSEngine
{
class OrbitalMousePolicyManager : public MousePolicyManager, public Singleton<OrbitalMousePolicyManager>
{
    using parent_type = MousePolicyManager;

protected:
    void VirtualInitialise() override;
};
} // namespace ECSEngine
