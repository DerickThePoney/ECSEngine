#include "stdafx.h"

#include "RocketManeuverNodeSystem.h"

#include "Common/GenericMessageIdentifiers.h"
#include "Common/GenericMessageManager.h"
#include "Common/TimeManager.h"
#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "NozzleEngineModule.h"
#include "PlaceManeuverNodeMessage.h"
#include "RenderingCore/DrawCommands.h"
#include "RocketManagerModule.h"
#include "RocketTrajectoryDrawConfig.h"
#include "TimeWarpManager.h"

namespace ECSEngine
{

namespace
{
void ComputeTimeToBurn(RocketManagerModule& rocket, const ModuleAccessor<RigidbodyModule>& rigidbodyAccessor, const ModuleAccessor<NozzleEngineModule>& engineAccessor)
{
    ManeuverNode& node = rocket.GetManeuverNode();

    float mass = 0.f;
    const EntityId engineId = rocket.ActiveEngine();
    const NozzleEngineModule* engine = engineId.Valid() ? engineAccessor[engineId] : nullptr;
    const float thrust = (engine != nullptr) ? engine->MaxThrust() : 0.f;
    if (!rocket.ComputeActiveTotalMass(rigidbodyAccessor, mass) || mass <= 0.f || thrust <= 1.e-4f)
    {
        node.SetTimeToBurn(node.TimeToNode());
        return;
    }

    const float deltaV = Length(node.BurnCommand());
    const double burnDuration = (double)deltaV * (double)mass / (double)thrust;
    node.SetTimeToBurn(node.TimeToNode() - 0.5 * burnDuration);
}

// Position on the sampled coast at `time`. Periapsis and apoapsis crosses have no sample times, so they are skipped.
// The coast is stored before its current-frame copy, so the first span that contains `time` is the path itself.
bool FindCoastPosition(const std::vector<TrajectoryPolyline>& polylines, double time, vec3& outPosition)
{
    if (time < 0.0)
        return false;

    for (const TrajectoryPolyline& line : polylines)
    {
        const u32 count = (u32)line.FPoints.size();
        // Dashed lines are the post-burn prediction. Their times restart at the node, so the marker stays on the solid coast.
        if (count < 2 || line.FTimes.size() != count || line.FbDashed)
            continue;

        for (u32 index = 0; index + 1u < count; ++index)
        {
            const double startTime = line.FTimes[index];
            const double endTime = line.FTimes[index + 1u];
            if (time < startTime || time > endTime)
                continue;

            const double span = endTime - startTime;
            const float blend = (span <= 1e-8) ? 0.f : (float)((time - startTime) / span);
            outPosition = line.FPoints[index] * (1.f - blend) + line.FPoints[index + 1u] * blend;
            return true;
        }
    }

    return false;
}
} // namespace

RocketManeuverNodeSystem::RocketManeuverNodeSystem()
{
    RegisterDependency<RocketManagerModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RigidbodyModule>(EEntityWorlds::STANDARD);
    RegisterDependency<NozzleEngineModule>(EEntityWorlds::STANDARD);
}

void RocketManeuverNodeSystem::VirtualUpdate()
{
    ModuleSystem::VirtualUpdate();

    ModuleAccessor<RocketManagerModule> rocketManagerAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodyAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<NozzleEngineModule> engineAccessor(EEntityWorlds::STANDARD);

    auto placeNode = [&rocketManagerAccessor, &rigidbodyAccessor, &engineAccessor](const PlaceManeuverNodeMessage& message)
    {
        foreachitem(rocket, rocketManagerAccessor)
        {
            ManeuverNode& node = rocket.GetManeuverNode();
            node.SetTimeToNode(message.FPathHoverTime);
            node.SetActive(true);
            ComputeTimeToBurn(rocket, rigidbodyAccessor, engineAccessor);
        }
    };
    GenericMessageManager::Instance().ProcessMessages<GenericMessageId::PLACE_MANEUVER_NODE, PlaceManeuverNodeMessage>(placeNode);

    const double DT = TimeManager::GameplayDeltaTime() * TimeWarpManager::Instance().CurrentTimeWarpMultiplier();
    foreachitem(rocket, rocketManagerAccessor)
    {
        ManeuverNode& node = rocket.GetManeuverNode();
        if (!node.Active())
        {
            continue;
        }

        node.SetTimeToBurn(node.TimeToBurn() - DT);
        node.SetTimeToNode(node.TimeToNode() - DT);
    }
}

void RocketManeuverNodeSystem::DrawDebug(Rendering::DrawCommandBuffer* buffer, const Rendering::MaterialInstanceHandle& material, const std::vector<TrajectoryPolyline>& polylines)
{
    if (buffer == nullptr)
        return;

    // Read the node while the rocket module is locked, then release it before submitting draw commands.
    LockControllers();
    ModuleAccessor<RocketManagerModule> rocketManagerAccessor(EEntityWorlds::STANDARD);

    struct NodeTimes
    {
        double TimeToNode = 0.0;
        double TimeToBurn = 0.0;
    };
    std::vector<NodeTimes> nodes;
    foreachitem(rocket, rocketManagerAccessor)
    {
        const ManeuverNode& node = rocket.GetManeuverNode();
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
