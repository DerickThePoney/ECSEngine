#include "stdafx.h"

#include "OrbitalLoader.h"

#include "ECSCore/EntityTemplate.h"
#include "ECSCore/EntityTemplateManager.h"
#include "ECSCore/EntityWorld.h"
#include "ECSCore/WorldIds.h"
#include "ECSCore/WorldManager.h"
#include "ECSGameplay_Common/ScenarioFactory.h"
#include "FuelTankModule.h"
#include "ImGuiTools/RocketRecipesEditor.h"
#include "ImGuiTools/TrajectoryDrawEditor.h"
#include "KeplerWarpModule.h"
#include "MapModeCameraMoverModule.h"
#include "NozzleEngineModule.h"
#include "OrbitalPathFollowerModule.h"
#include "OrbitalScenarioUpdater.h"
#include "OrbitalTrajectoryDrawEditor.h"
#include "RocketRecipesEditor.h"
#include "PlanetAtmosphereModule.h"
#include "PlanetGravityModule.h"
#include "PlanetOrbitDrawConfig.h"
#include "PlanetaryBodySampledDataModule.h"
#include "PlayerControlledRocketModule.h"
#include "RocketCameraMoverModule.h"
#include "RocketFlightSampledDataModule.h"
#include "RocketManagerModule.h"
#include "RocketPartAeroModule.h"
#include "RocketRecipesManager.h"
#include "RocketTrajectoryDrawConfig.h"

CEREAL_REGISTER_TYPE(ECSEngine::OrbitalLoader);
CEREAL_REGISTER_POLYMORPHIC_RELATION(ECSEngine::ILoader, ECSEngine::OrbitalLoader);

namespace ECSEngine
{
namespace
{
IScenarioUpdater* CreateOrbitalScenario(const std::string& scenarioFile, bool forceReload)
{
    OrbitalScenarioUpdater* scene = new OrbitalScenarioUpdater();
    scene->SetScenario(scenarioFile, forceReload);
    return scene;
}
} // namespace

bool OrbitalLoader::VirtualInitialise()
{
    ILoader::VirtualInitialise();

    EntityWorld* world = WorldManager::Instance().GetWorldIFP(EEntityWorlds::STANDARD);
    AssertRelease(world != nullptr);
    world->AddController<RocketManagerModule>();
    world->AddController<PlanetGravityModule>();
    world->AddController<PlanetAtmosphereModule>();
    world->AddController<NozzleEngineModule>();
    world->AddController<FuelTankModule>();
    world->AddController<OrbitalPathFollowerModule>();
    world->AddController<KeplerWarpModule>();
    world->AddController<RocketFlightSampledDataModule>();
    world->AddController<PlanetaryBodySampledDataModule>();
    world->AddController<RocketPartAeroModule>();
    world->AddController<PlayerControlledRocketModule>();

    world = WorldManager::Instance().GetWorldIFP(EEntityWorlds::CAMERA);
    AssertRelease(world != nullptr);
    world->AddController<RocketCameraMoverModule>();
    world->AddController<MapModeCameraMoverModule>();

    SetScenarioFactory(&CreateOrbitalScenario);

    PlanetOrbitDrawConfig::CreateIFP();
    PlanetOrbitDrawConfig::Instance().Initialize();
    RocketTrajectoryDrawConfig::CreateIFP();
    RocketTrajectoryDrawConfig::Instance().Initialize();
    ImGUITools::SetTrajectoryDrawEditorDrawer(&ImGUITools::DrawOrbitalTrajectoryDrawEditor);
    ImGUITools::SetRocketRecipesEditorDrawer(&ImGUITools::DrawOrbitalRocketRecipesEditor);

    RocketRecipesManager::CreateIFP();
    RocketRecipesManager::Instance().Initialize();

    EntityTemplateManager& templates = EntityTemplateManager::Instance();
    const u32 templateCount = templates.GetEntityTemplatesNumber();
    forrange(i, 0, templateCount)
    {
        EntityTemplate* entityTemplate = templates.GetEntityTemplateForWriting(static_cast<u32>(i));
        if (!entityTemplate->HasModule<RocketManagerModule>())
            continue;

        const ModuleTemplate* module = entityTemplate->GetModuleTemplate<RocketManagerModule>();
        static_cast<const RocketManagerModuleTemplate*>(module)->ValidateRecipe();
    }

    return true;
}

void OrbitalLoader::VirtualShutdown()
{
    ILoader::VirtualShutdown();

    RocketRecipesManager::Instance().Shutdown();
    RocketRecipesManager::Destroy();

    ImGUITools::SetTrajectoryDrawEditorDrawer(nullptr);

    if (RocketTrajectoryDrawConfig::HasInstance())
        RocketTrajectoryDrawConfig::Destroy();
    if (PlanetOrbitDrawConfig::HasInstance())
        PlanetOrbitDrawConfig::Destroy();
}
} // namespace ECSEngine
