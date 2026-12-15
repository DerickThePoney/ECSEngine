#include "stdafx.h"

#include "RocketSteeringSystem.h"

#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "NozzleEngineModule.h"
#include "Physics/PhysicsAPI.h"
#include "PlayerControlledRocketModule.h"
#include "RocketFlightSampledDataModule.h"

namespace ECSEngine
{
RocketSteeringSystem::RocketSteeringSystem()
{
    RegisterDependency<PlayerControlledRocketModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RocketFlightSampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<NozzleEngineModule>(EEntityWorlds::STANDARD);
}

void RocketSteeringSystem::VirtualUpdate()
{
    ModuleSystem::VirtualUpdate();

    ModuleAccessor<PlayerControlledRocketModule> playerControlledRocketAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketFlightSampledDataModule> sampleAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<NozzleEngineModule> nozzleEngineAccessor(EEntityWorlds::STANDARD);

    AssertRelease(playerControlledRocketAccessor.size() <= 1); // Pour l'instant on en prend qu'un !!

    foreachitemconst(controlledRocket, playerControlledRocketAccessor)
    {
        const RocketFlightSampledDataModule* sample = sampleAccessor[controlledRocket.ControlledRocket()];
        AssertRelease(sample != nullptr);
        forrange(i, 0, sample->PreForce().FActiveEngineJoints.size())
        {
            const Physics::PhysicsJointHandle NozzleJointHandle = sample->PreForce().FActiveEngineJoints[i];
            if (!NozzleJointHandle.IsValid())
            {
                continue;
            }

            const NozzleEngineModule* engine = nozzleEngineAccessor[sample->PreForce().FActiveEngines[i]];
            AssertRelease(engine);
            if (!engine->IsActivated())
                continue;

            const vec3& TargetAngle = controlledRocket.TargetSteeringAngle();
            const float Torque = controlledRocket.IsSteering() ? 500.f : 50.f;
            Physics::SetBallTargetEulerAngles(NozzleJointHandle, true, TargetAngle, 15.f, Torque);
        }
    }
}
} // namespace ECSEngine