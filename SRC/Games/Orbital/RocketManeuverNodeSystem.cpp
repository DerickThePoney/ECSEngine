#include "stdafx.h"

#include "RocketManeuverNodeSystem.h"

#include "Common/GenericMessageIdentifiers.h"
#include "Common/GenericMessageManager.h"
#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "NozzleEngineModule.h"
#include "PlaceManeuverNodeMessage.h"
#include "RocketManagerModule.h"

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
}
} // namespace ECSEngine
