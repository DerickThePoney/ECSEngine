#pragma once
#include "CoastEnergyCorrectionSystem.h"
#include "DebrisLifetimeSystem.h"
#include "ECSGameplay_Common/IScenarioUpdater.h"
#include "ECSGameplay_Common/PhysicsUpdateSystem.h"
#include "ECSGameplay_Common/SynchroWithRenderSystem.h"
#include "KeplerWarpAdvanceSystem.h"
#include "KeplerWarpCaptureSystem.h"
#include "OrbitalCameraMoverSystem.h"
#include "PhysicsFloatingOriginSystem.h"
#include "PlanetaryBodySampleDataSystem.h"
#include "PlanetGravitySystem.h"
#include "PlanetOrbitDrawerSystem.h"
#include "PlanetOrbitalPathFollowingSystem.h"
#include "RocketTrajectoryDrawerSystem.h"
#include "RocketControllerSystem.h"
#include "RocketDragSystem.h"
#include "RocketFlightSampleDataSystem.h"
#include "RocketManeuverNodeSystem.h"
#include "RocketMassSystem.h"
#include "RocketSASSystem.h"
#include "RocketStagingSystem.h"
#include "RocketSteeringSystem.h"
#include "RocketThrustSystem.h"
#include "RocketUIController.h"

namespace ECSEngine
{
class SceneScenario;

class OrbitalScenarioUpdater : public IScenarioUpdater
{
public:
    OrbitalScenarioUpdater();
    ~OrbitalScenarioUpdater() override;

    void Initialise() override;
    void Destroy() override;
    void RealtimeUpdate() override;
    void GameplayUpdate() override;
    void UIUpdate() override;
    void DebugRender() override;
    void Render() override;
    void EndUpdate() override;

    void SetScenario(const std::string& parScenarioFile, bool bForceReload = false);

private:
    SceneScenario* FScenario = nullptr;
    std::string FScenarioFileName;

    PhysicsFloatingOriginSystem FFloatingOriginSystem;
    OrbitalCameraMoverSystem FCameraMoverSystem;
    SynchroWithRenderSystem FRenderingSystem;
    PhysicsUpdateSystem FPhysicsSystem;
    RocketControllerSystem FRocketControllerSystem;
    RocketSteeringSystem FRocketSteeringSystem;
    RocketThrustSystem FRocketThrustSystem;
    RocketSASSystem FRocketSASSystem;
    RocketDragSystem FRocketDragSystem;
    RocketFlightSampleDataSystem FRocketFlightSampleDataSystem;
    PlanetaryBodySampleDataSystem FPlanetaryBodySampleDataSystem;
    DebrisLifetimeSystem FDebrisLifetimeSystem;
    PlanetGravitySystem FPlanetGravitySystem;
    CoastEnergyCorrectionSystem FCoastEnergyCorrectionSystem;
    RocketManeuverNodeSystem FRocketManeuverNodeSystem;
    RocketMassSystem FRocketMassSystem;
    RocketStagingSystem FRocketStagingSystem;
    PlanetOrbitalPathFollowingSystem FPlanetOrbitSystem;
    PlanetOrbitDrawerSystem FPlanetOrbitDrawer;
    RocketTrajectoryDrawerSystem FRocketTrajectoryDrawer;
    KeplerWarpCaptureSystem FKeplerWarpCaptureSystem;
    KeplerWarpAdvanceSystem FKeplerWarpAdvanceSystem;

    UI::RocketUIController FRocketUIController;
};
} // namespace ECSEngine
