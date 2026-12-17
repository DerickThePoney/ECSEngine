#include "stdafx.h"

#include "RocketStagingSystem.h"

#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "NozzleEngineModule.h"
#include "PlayerControlledRocketModule.h"
#include "RocketManagerModule.h"

namespace ECSEngine
{
RocketStagingSystem::RocketStagingSystem()
{
    RegisterDependency<PlayerControlledRocketModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RocketManagerModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RigidbodyModule>(EEntityWorlds::STANDARD);
    RegisterDependency<NozzleEngineModule>(EEntityWorlds::STANDARD);
}

void RocketStagingSystem::VirtualUpdate()
{
    ModuleSystem::VirtualUpdate();

    ModuleAccessor<PlayerControlledRocketModule> playerControlledRocketAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketManagerModule> rocketManagerAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodyAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<NozzleEngineModule> nozzleEnginesAccessor(EEntityWorlds::STANDARD);

    foreachitem(controlledRocket, playerControlledRocketAccessor)
    {
        controlledRocket.Stage(rocketManagerAccessor, rigidbodyAccessor, nozzleEnginesAccessor);
    }
}
} // namespace ECSEngine
