#include "stdafx.h"

#include "RocketManeuverNodeSystem.h"

#include "Common/GenericMessageIdentifiers.h"
#include "Common/GenericMessageManager.h"
#include "Common/TimeManager.h"
#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "FuelTankModule.h"
#include "NozzleEngineModule.h"
#include "PlaceManeuverNodeMessage.h"
#include "PlayerControlledRocketModule.h"
#include "RenderingCore/DrawCommands.h"
#include "RocketManagerModule.h"
#include "RocketTrajectoryDrawConfig.h"
#include "RocketTrajectoryDrawerSystem.h"
#include "TimeWarpManager.h"

namespace ECSEngine
{

namespace
{
void ComputeTimeToBurn(PlayerControlledRocketModule& controlledRocket,
      const ModuleAccessor<RocketManagerModule>& rocketManagerAccessor,
      const ModuleAccessor<RigidbodyModule>& rigidbodyAccessor,
      const ModuleAccessor<NozzleEngineModule>& engineAccessor,
      const ModuleAccessor<FuelTankModule>& fuelTankAccessor)
{
    ManeuverNode& node = controlledRocket.GetManeuverNode();

    const RocketManagerModule* rocketManager = rocketManagerAccessor[controlledRocket.ControlledRocket()];
    AssertRelease(rocketManager != nullptr);

    float mass = 0.f;

    std::vector<EntityId> Engines;
    rocketManager->ActiveEngines(Engines);
    float thrust = 0.f;
    foreachitemconst(engineId, Engines)
    {
        const NozzleEngineModule* engine = engineId.Valid() ? engineAccessor[engineId] : nullptr;
        if (engine == nullptr || !engine->IsActivated())
            continue;
        const FuelTankModule* fuelTank = fuelTankAccessor[engine->AssociatedFuelTank()];
        if (fuelTank == nullptr || fuelTank->IsTankEmpty())
            continue;
        thrust += engine->MaxThrust();
    }
    if (!rocketManager->ComputeActiveTotalMass(rigidbodyAccessor, mass) || mass <= 0.f || thrust <= 1.e-4f)
    {
        node.SetTimeToBurn(node.TimeToNode());
        return;
    }

    const float deltaV = Length(node.BurnCommand());
    const double burnDuration = (double)deltaV * (double)mass / (double)thrust;
    node.SetTimeToBurn(node.TimeToNode() - 0.5 * burnDuration);
}

} // namespace

RocketManeuverNodeSystem::RocketManeuverNodeSystem()
{
    RegisterDependency<PlayerControlledRocketModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RocketManagerModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RigidbodyModule>(EEntityWorlds::STANDARD);
    RegisterDependency<NozzleEngineModule>(EEntityWorlds::STANDARD);
    RegisterDependency<FuelTankModule>(EEntityWorlds::STANDARD);
}

void RocketManeuverNodeSystem::VirtualUpdate()
{
    ModuleSystem::VirtualUpdate();

    ModuleAccessor<PlayerControlledRocketModule> playerControlledRocketAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RocketManagerModule> rocketManagerAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodyAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<NozzleEngineModule> engineAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<FuelTankModule> fuelTankAccessor(EEntityWorlds::STANDARD);

    auto placeNode = [&playerControlledRocketAccessor, &rocketManagerAccessor, &rigidbodyAccessor, &engineAccessor, &fuelTankAccessor](const PlaceManeuverNodeMessage& message)
    {
        foreachitem(controlledRocket, playerControlledRocketAccessor)
        {
            ManeuverNode& node = controlledRocket.GetManeuverNode();
            node.SetTimeToNode(message.FPathHoverTime);
            node.SetActive(true);
            ComputeTimeToBurn(controlledRocket, rocketManagerAccessor, rigidbodyAccessor, engineAccessor, fuelTankAccessor);
        }
    };
    GenericMessageManager::Instance().ProcessMessages<GenericMessageId::PLACE_MANEUVER_NODE, PlaceManeuverNodeMessage>(placeNode);

    const double DT = TimeManager::GameplayDeltaTime() * TimeWarpManager::Instance().CurrentTimeWarpMultiplier();
    foreachitem(controlledRocket, playerControlledRocketAccessor)
    {
        ManeuverNode& node = controlledRocket.GetManeuverNode();
        if (!node.Active())
        {
            continue;
        }

        node.SetTimeToBurn(node.TimeToBurn() - DT);
        // Hold the node on the ship once it arrives. A negative time drops the dashed leg while the burn is still going.
        const double timeToNode = node.TimeToNode() - DT;
        node.SetTimeToNode(timeToNode < 0.0 ? 0.0 : timeToNode);
    }
}

void RocketManeuverNodeSystem::DrawDebug(Rendering::DrawCommandBuffer* buffer, const Rendering::MaterialInstanceHandle& material, const std::vector<TrajectoryPolyline>& polylines)
{
    if (buffer == nullptr)
        return;

    // Read the node while the rocket module is locked, then release it before submitting draw commands.
    LockControllers();
    ModuleAccessor<PlayerControlledRocketModule> playerControlledRocketAccessor(EEntityWorlds::STANDARD);

    struct NodeTimes
    {
        double TimeToNode = 0.0;
        double TimeToBurn = 0.0;
    };
    std::vector<NodeTimes> nodes;
    foreachitem(controlledRocket, playerControlledRocketAccessor)
    {
        const ManeuverNode& node = controlledRocket.GetManeuverNode();
        if (!node.Active())
            continue;
        nodes.push_back({ node.TimeToNode(), node.TimeToBurn() });
    }
    UnlockControllers();

    // Same colors as the planned node circle and burn-start circle. Fixed radii stand in for the camera-facing rings.
    const u32 nodeColor = RocketTrajectoryDrawConfig::HasInstance() ? RocketTrajectoryDrawConfig::Instance().NodeCircleColorPacked() : 0xFFFFFFFFu;
    const u32 burnColor = RocketTrajectoryDrawConfig::HasInstance() ? RocketTrajectoryDrawConfig::Instance().BurnStartCircleColorPacked() : 0xFF268CFFu;
    constexpr float nodeRadius = 200.f;
    constexpr float burnRadius = 120.f;

    for (const NodeTimes& node : nodes)
    {
        vec3 position;
        if (FindCoastPosition(polylines, node.TimeToNode, position))
            buffer->DrawDebugSphere(material, position, nodeRadius, nodeColor);

        // A negative burn time means the burn should already have started, so there is no future point to mark.
        if (FindCoastPosition(polylines, node.TimeToBurn, position))
            buffer->DrawDebugSphere(material, position, burnRadius, burnColor);
    }
}
} // namespace ECSEngine
