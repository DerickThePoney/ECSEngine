#include "stdafx.h"

#include "RocketSteeringSystem.h"

#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "NozzleEngineModule.h"
#include "Physics/PhysicsAPI.h"
#include "RocketFlightSampledDataModule.h"
#include "RocketManagerModule.h"

namespace ECSEngine
{
RocketSteeringSystem::RocketSteeringSystem()
{
    RegisterDependency<RocketManagerModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RocketFlightSampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<NozzleEngineModule>(EEntityWorlds::STANDARD);
}

void RocketSteeringSystem::VirtualUpdate()
{
    ModuleSystem::VirtualUpdate();

    ModuleAccessor<RocketManagerModule> rocketManagerAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketFlightSampledDataModule> sampleAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<NozzleEngineModule> nozzleEngineAccessor(EEntityWorlds::STANDARD);

    AssertRelease(rocketManagerAccessor.size() <= 1); // Pour l'instant on en prend qu'un !!

    foreachitemconst(rocketManager, rocketManagerAccessor)
    {
        const RocketFlightSampledDataModule* sample = sampleAccessor[rocketManager.UnitId()];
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

            const vec3& TargetAngle = rocketManager.TargetSteeringAngle();
            const float Torque = rocketManager.IsSteering() ? 500.f : 50.f;
            Physics::SetBallTargetEulerAngles(NozzleJointHandle, true, TargetAngle, 15.f, Torque);
        }
    }
}
} // namespace ECSEngine