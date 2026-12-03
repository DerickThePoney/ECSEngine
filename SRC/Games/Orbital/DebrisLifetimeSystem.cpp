#include "stdafx.h"

#include "DebrisLifetimeSystem.h"

#include "Common/TimeManager.h"
#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "RocketFlightSampledDataModule.h"
#include "RocketManagerModule.h"
#include "TimeWarpManager.h"

namespace ECSEngine
{
DebrisLifetimeSystem::DebrisLifetimeSystem()
{
    RegisterDependency<RocketManagerModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RocketFlightSampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RigidbodyModule>(EEntityWorlds::STANDARD);
}

void DebrisLifetimeSystem::VirtualUpdate()
{
    ModuleSystem::VirtualUpdate();

    ModuleAccessor<RocketManagerModule> rocketManagerAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketFlightSampledDataModule> sampleAccessor(EEntityWorlds::STANDARD);

    const bool bIsWarping = TimeWarpManager::Instance().CurrentTimeWarpMultiplier() > 1;
    const float DT = TimeManager::GameplayDeltaTime();
    foreachitem(rocket, rocketManagerAccessor)
    {
        RocketFlightSampledDataModule* sample = sampleAccessor[rocket.UnitId()];
        AssertRelease(sample != nullptr);

        if (bIsWarping)
        {
            rocket.KillAllDebris();
            sample->Debris().clear();
            continue;
        }

        auto KillAt = [&rocket, sample](u32 index)
        {
            if (index < sample->Debris().size())
                sample->Debris().erase(sample->Debris().begin() + index);
            rocket.KillDebris(index);
        };

        rocket.IncrementDebrisLifetime(DT);
        reverseforrange(i, 0, rocket.DebrisCount())
        {
            if (rocket.LifetimeForDebrisIndex(i) > rocket.DebrisMaxLifetime())
                KillAt(i);
        }

        const RocketFlightPhaseSample& phase = sample->PreForce();
        if (!phase.FVessel.FbValid)
            continue;

        const float CullRadius = rocket.DebrisCullRadius();
        reverseforrange(i, 0, rocket.DebrisCount())
        {
            if (i >= sample->Debris().size() || !sample->Debris()[i].FbValid)
                continue;

            if (LengthSq(sample->Debris()[i].FPosition - phase.FVessel.FPosition) > (CullRadius * CullRadius))
                KillAt(i);
        }
    }
}
} // namespace ECSEngine
