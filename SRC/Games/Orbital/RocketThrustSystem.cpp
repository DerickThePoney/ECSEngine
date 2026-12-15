#include "stdafx.h"

#include "RocketThrustSystem.h"

#include "Common/TimeManager.h"
#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "FuelTankModule.h"
#include "ManeuverNodeHelpers.h"
#include "NozzleEngineModule.h"
#include "OrbitalPathFollowerModule.h"
#include "Physics/PhysicsAPI.h"
#include "PlanetGravityModule.h"
#include "PlanetaryBodySampledDataModule.h"
#include "PlayerControlledRocketModule.h"
#include "RocketFlightSampledDataModule.h"
#include "RocketManagerModule.h"
#include "RocketTrajectoryDrawerSystem.h"

namespace ECSEngine
{
namespace
{
constexpr float kManeuverBurnClearSpeed = 0.05f;
}

RocketThrustSystem::RocketThrustSystem()
{
    RegisterDependency<RocketManagerModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlayerControlledRocketModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RocketFlightSampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RigidbodyModule>(EEntityWorlds::STANDARD);
    RegisterDependency<NozzleEngineModule>(EEntityWorlds::STANDARD);
    RegisterDependency<FuelTankModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetaryBodySampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetGravityModule>(EEntityWorlds::STANDARD);
    RegisterDependency<OrbitalPathFollowerModule>(EEntityWorlds::STANDARD);
}

void RocketThrustSystem::VirtualUpdate()
{
    ModuleSystem::VirtualUpdate();

    ModuleAccessor<PlayerControlledRocketModule> playerControlledRocketAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketManagerModule> rocketManagerAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketFlightSampledDataModule> sampleAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodyAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<NozzleEngineModule> nozzleEngineAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<FuelTankModule> bodyTankAccessor(EEntityWorlds::STANDARD);

    AssertRelease(rocketManagerAccessor.size() <= 1); // Pour l'instant on en prend qu'un !!
    const float DT = TimeManager::GameplayDeltaTime();

    // 1. Set the throttle
    foreachitem(controlledRocket, playerControlledRocketAccessor)
    {
        const EntityId& ControlledRocketId = controlledRocket.ControlledRocket();
        AssertRelease(ControlledRocketId.Valid());

        const RocketManagerModule* rocketManager = rocketManagerAccessor[ControlledRocketId];
        AssertRelease(rocketManager != nullptr);

        std::vector<EntityId> RocketEngines;
        rocketManager->ActiveEngines(RocketEngines);
        if (RocketEngines.empty())
            continue;

        foreachitemconst(EngineId, RocketEngines)
        {
            NozzleEngineModule* nozzleEngine = nozzleEngineAccessor[EngineId];
            AssertRelease(nozzleEngine != nullptr);
            if (!nozzleEngine->IsActivated())
            {
                continue;
            }

            nozzleEngine->SetThrottle(controlledRocket.RocketThrottle());
        }
    }

    // 2. Push the rocket
    foreachitem(nozzleEngine, nozzleEngineAccessor)
    {
        const EntityId EngineId = nozzleEngine.UnitId();
        if (!nozzleEngine.IsActivated())
        {
            nozzleEngine.SetPropulsionApplied(vec3(0.f));
            continue;
        }

        if (nozzleEngine.Throttle() <= 0.f)
        {
            nozzleEngine.SetPropulsionApplied(vec3(0.f));
            continue;
        }

        const EntityId FuelTankId = nozzleEngine.AssociatedFuelTank();
        AssertRelease(FuelTankId.Valid());
        FuelTankModule* fuelTankBody = bodyTankAccessor[FuelTankId];
        AssertRelease(fuelTankBody != nullptr);

        if (fuelTankBody->IsTankEmpty())
        {
            nozzleEngine.SetPropulsionApplied(vec3(0.f));
            continue;
        }

        RigidbodyModule* NozzleBody = rigidbodyAccessor[EngineId];
        AssertRelease(NozzleBody != nullptr);

        quat BodyOrientation;
        Physics::GetBodyOrientation(NozzleBody->BodyHandle(), BodyOrientation);

        // burn fuel and update body mass
        const float CurrentRemainingFuelMass = fuelTankBody->CurrentRemainingFuelMass();
        const float FuelFlow = nozzleEngine.FuelFlow() * DT;
        fuelTankBody->SetCurrentRemainingFuelMass(Max(0.f, CurrentRemainingFuelMass - FuelFlow));

        const float ConsumptionRatio = (FuelFlow > 1e-6f) ? Clamp01((CurrentRemainingFuelMass - fuelTankBody->CurrentRemainingFuelMass()) / FuelFlow) : 0.f;

        const float Prop = ConsumptionRatio * nozzleEngine.Throttle() * nozzleEngine.MaxThrust();
        vec3 PropulsionForce = (mat4(BodyOrientation) * vec4(0.f, Prop, 0.f, 0.f)).xyz();
        Physics::AddForceToBody(NozzleBody->BodyHandle(), PropulsionForce, false);
        nozzleEngine.SetPropulsionApplied(PropulsionForce);
    }

    // 3. Consumme the maneuver node
    foreachitem(controlledRocket, playerControlledRocketAccessor)
    {
        const EntityId& controlledRocketId = controlledRocket.ControlledRocket();

        RocketManagerModule* rocketManager = rocketManagerAccessor[controlledRocketId];
        AssertRelease(rocketManager != nullptr);
        const RocketFlightSampledDataModule* sample = sampleAccessor[controlledRocketId];
        AssertRelease(sample != nullptr);

        std::vector<EntityId> RocketEngines;
        rocketManager->ActiveEngines(RocketEngines);
        if (RocketEngines.empty())
        {
            rocketManager->SetEngineFiring(false);
            continue;
        }

        ManeuverNode& maneuverNode = controlledRocket.GetManeuverNode();
        const RocketFlightPhaseSample& phase = sample->PreForce();
        const float mass = phase.FVessel.FMass;
        if (!(maneuverNode.Active() && phase.FVessel.FbValid && phase.FbParentPoseValid && mass > 0.f))
        {
            // Set the engine firing flag on the rocket manager
            bool bEngineFiring = false;
            foreachitemconst(EngineId, RocketEngines)
            {
                NozzleEngineModule* nozzleEngine = nozzleEngineAccessor[EngineId];
                AssertRelease(nozzleEngine != nullptr);
                if (!nozzleEngine->IsActivated())
                {
                    continue;
                }

                if (LengthSq(nozzleEngine->PropulsionApplied()) < 1e-4f)
                    continue;

                bEngineFiring = true;
            }

            rocketManager->SetEngineFiring(bEngineFiring);
            continue;
        }

        bool bEngineFiring = false;
        foreachitemconst(EngineId, RocketEngines)
        {
            NozzleEngineModule* nozzleEngine = nozzleEngineAccessor[EngineId];
            AssertRelease(nozzleEngine != nullptr);
            if (!nozzleEngine->IsActivated())
            {
                continue;
            }

            // Subtract this tick of thrust from the maneuver command. Gravity and drag stay in the propagated state.
            if (LengthSq(nozzleEngine->PropulsionApplied()) < 1e-4f)
                continue;

            bEngineFiring = true;
            const vec3 WorldDV = nozzleEngine->PropulsionApplied() * DT / mass;
            vec3 relativePosition;
            vec3 relativeVelocity;
            bool bHaveFrame = false;
            if (maneuverNode.TimeToNode() > 0.0)
            {
                bHaveFrame = PredictCoastRelativeMotion(phase, maneuverNode.TimeToNode(), relativePosition, relativeVelocity);
            }
            else
            {
                relativePosition = phase.FVessel.FPosition - phase.FParentPosition;
                relativeVelocity = phase.FVessel.FVelocity - phase.FParentVelocity;
                bHaveFrame = true;
            }

            vec3 spentCommand;
            if (bHaveFrame && ManeuverNodeHelpers::BurnCommandFromWorldDeltaV(relativePosition, relativeVelocity, WorldDV, spentCommand))
            {
                const vec3 remaining = maneuverNode.BurnCommand() - spentCommand;
                if (Length(remaining) < kManeuverBurnClearSpeed)
                {
                    maneuverNode.SetActive(false);
                    maneuverNode.SetBurnCommand(vec3(0.f));
                    maneuverNode.SetTimeToNode(0.0);
                    maneuverNode.SetTimeToBurn(0.0);
                }
                else
                {
                    maneuverNode.SetBurnCommand(remaining);
                }
            }
        }

        rocketManager->SetEngineFiring(bEngineFiring);
    }
}
} // namespace ECSEngine