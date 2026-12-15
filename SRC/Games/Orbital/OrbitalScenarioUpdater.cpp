#include "stdafx.h"

#include "OrbitalScenarioUpdater.h"

#include "Application/SceneScenario.h"
#include "Common/CameraManager.h"
#include "Common/MemoryTracker.h"
#include "Common/Resource.h"
#include "Common/ResourceCache.h"
#include "Common/ResourceHandle.h"
#include "Common/TimeManager.h"
#include "ECSCore/AdjustableDebugParameters.h"
#include "ECSCore/WorldManager.h"
#include "ECSGameplay_Common/PhysicsJointSpawner.h"
#include "ImGuiTools/MemoryTrackerWindow.h"
#include "OrbitalMousePolicyManager.h"
#include "Physics/PhysicsAPI.h"
#include "PlaceManeuverNodeMousePolicy.h"
#include "PlanetarySOIManager.h"
#include "Rendering/FinalCombinePass.h"
#include "Rendering/GameRenderer.h"
#include "RenderingCore/BGFXRenderingBackend.h"
#include "RenderingCore/DrawCommands.h"
#include "RenderingCore/GFXRepresentationManager.h"
#include "RenderingCore/GLFWDisplayWindowHandler.h"
#include "RenderingCore/ImguiRenderer.h"
#include "RenderingCore/MaterialManager.h"
#include "RocketDetachedPartsManager.h"
#include "TimeWarpManager.h"
#include "UICore/RMLUIManager.h"

namespace ECSEngine
{
OrbitalScenarioUpdater::OrbitalScenarioUpdater() = default;

OrbitalScenarioUpdater::~OrbitalScenarioUpdater()
{
    delete FScenario;
}

void OrbitalScenarioUpdater::SetScenario(const std::string& parScenarioFile, bool bForceReload)
{
    MemoryCategoryScope scope(MemoryCategory::SceneLoad);
    FScenarioFileName = parScenarioFile;
    AssertRelease(FScenario == nullptr);
    Resource r(parScenarioFile);
    auto handle = GlobalResourceCache::Instance().FCache->GetResourceHandle(&r);
    if (bForceReload)
    {
        GlobalResourceCache::Instance().FCache->ForceReleaseResource(handle);
        handle = GlobalResourceCache::Instance().FCache->GetResourceHandle(&r);
    }

    ResourceBuffer buff = handle->GetResourceBuffer();
    std::istream istr(&buff, std::istream::in);
    cereal::JSONInputArchive ar(istr);

    FScenario = new SceneScenario();
    ar(*FScenario);
}

void OrbitalScenarioUpdater::Initialise()
{
    MemoryCategoryScope scope(MemoryCategory::SceneLoad);
    Rendering::GameRenderer::CreateIFP();
    Rendering::GameRenderer::Instance().Initialise();

    UI::RmlUiManager::CreateIFP();
    UI::RmlUiManager::Instance().Initialise();

    Rendering::FinalCombinePass::CreateIFP();
    Rendering::FinalCombinePass::Instance().Initialise();

    AssertRelease(FScenario != nullptr);
    FFloatingOriginSystem.Init();
    FCameraMoverSystem.Init();
    FRenderingSystem.Init();
    FPhysicsSystem.Init();
    FRocketControllerSystem.Init();
    FRocketSteeringSystem.Init();
    FRocketThrustSystem.Init();
    FRocketSASSystem.Init();
    FRocketDragSystem.Init();
    FRocketFlightSampleDataSystem.Init();
    FPlanetaryBodySampleDataSystem.Init();
    FDebrisLifetimeSystem.Init();
    FPlanetGravitySystem.Init();
    FCoastEnergyCorrectionSystem.Init();
    FRocketManeuverNodeSystem.Init();
    FRocketMassSystem.Init();
    FRocketStagingSystem.Init();
    FPlanetOrbitSystem.Init();
    FPlanetOrbitDrawer.Init();
    FRocketTrajectoryDrawer.Init();
    FKeplerWarpCaptureSystem.Init();
    FKeplerWarpAdvanceSystem.Init();

    RocketDetachedPartsManager::CreateIFP();

    PlanetarySOIManager::CreateIFP();

    PhysicsJointSpawner::CreateIFP();

    TimeWarpManager::CreateIFP();
    TimeWarpManager::Instance().Initialize();

    OrbitalMousePolicyManager::CreateIFP();
    OrbitalMousePolicyManager::Instance().Initialise();
    PlaceManeuverNodeMousePolicy* placeNode = OrbitalMousePolicyManager::Instance().GetMousePolicy<PlaceManeuverNodeMousePolicy>(MousePolicyType::PLACE_MANEUVER_NODE);
    if (placeNode != nullptr)
        placeNode->SetTrajectoryDrawer(&FRocketTrajectoryDrawer);
    FRocketSASSystem.SetTrajectoryDrawer(&FRocketTrajectoryDrawer);

    FRocketUIController.Init();

    FScenario->Initialise();
}

void OrbitalScenarioUpdater::Destroy()
{
    WorldManager::Instance().DestroyAllRemainingEntities();

    if (FScenario != nullptr)
    {
        FScenario->Destroy();
        delete FScenario;
        FScenario = nullptr;
    }

    FRocketUIController.Destroy();

    if (OrbitalMousePolicyManager::HasInstance())
    {
        OrbitalMousePolicyManager::Instance().Shutdown();
        OrbitalMousePolicyManager::Destroy();
    }

    TimeWarpManager::Destroy();
    PlanetarySOIManager::Destroy();

    RocketDetachedPartsManager::Destroy();

    if (PhysicsJointSpawner::HasInstance())
    {
        PhysicsJointSpawner::Instance().Finalize();
        PhysicsJointSpawner::Delete();
    }
    FFloatingOriginSystem.Destroy();
    FRocketManeuverNodeSystem.Destroy();
    FRocketMassSystem.Destroy();
    FRocketStagingSystem.Destroy();
    FRocketSASSystem.Destroy();
    FRocketDragSystem.Destroy();
    FRocketFlightSampleDataSystem.Destroy();
    FPlanetaryBodySampleDataSystem.Destroy();
    FDebrisLifetimeSystem.Destroy();
    FRocketThrustSystem.Destroy();
    FRocketSteeringSystem.Destroy();
    FRocketControllerSystem.Destroy();
    FPhysicsSystem.Destroy();
    FRenderingSystem.Destroy();
    FCameraMoverSystem.Destroy();
    FPlanetGravitySystem.Destroy();
    FCoastEnergyCorrectionSystem.Destroy();
    FPlanetOrbitSystem.Destroy();
    FPlanetOrbitDrawer.Destroy();
    FRocketTrajectoryDrawer.Destroy();
    FKeplerWarpCaptureSystem.Destroy();
    FKeplerWarpAdvanceSystem.Destroy();

    Rendering::FinalCombinePass::Instance().Shutdown();
    Rendering::FinalCombinePass::Destroy();

    UI::RmlUiManager::Instance().Shutdown();
    UI::RmlUiManager::Destroy();

    Rendering::GameRenderer::Instance().Shutdown();
    Rendering::GameRenderer::Destroy();
}

void OrbitalScenarioUpdater::RealtimeUpdate()
{
    MemoryCategoryScope scope(MemoryCategory::Gameplay);
    FRocketControllerSystem.Update();
}

void OrbitalScenarioUpdater::GameplayUpdate()
{
    MemoryCategoryScope scope(MemoryCategory::Gameplay);
    SCOPED_PROFILE_SIMPLE;

    AssertRelease(FScenario != nullptr);

    RocketDetachedPartsManager::Instance().OnFrameStart();

    TimeWarpManager::Instance().ClampToAltitude();

    const bool bIsWarping = TimeWarpManager::Instance().CurrentTimeWarpMultiplier() > 1;
    if (!bIsWarping)
        FFloatingOriginSystem.Update();

    // At 1x the sphere-of-influence test runs after the pre-force sample, once the moon has moved.
    if (bIsWarping)
        PlanetarySOIManager::Instance().Update();

    FScenario->Update();
    FRocketManeuverNodeSystem.Update();

    // Warp drops every debris group before the rails step. At 1x the cull runs after the pre-force sample.
    if (bIsWarping)
        FDebrisLifetimeSystem.Update();

    if (bIsWarping)
    {
        SCOPED_PROFILE(OrbitalScenarioUpdater::GameplayUpdate::TimeWarping);
        FCoastEnergyCorrectionSystem.Update();
        FKeplerWarpCaptureSystem.Update();
        FRocketFlightSampleDataSystem.CapturePreForce();

        u32 WarpMultiplier = TimeWarpManager::Instance().CurrentTimeWarpMultiplier();
        double InitialRemainingDT = TimeManager::GameplayDeltaTime() * WarpMultiplier;
        double RemainingDT = InitialRemainingDT;
        while (RemainingDT > 0 && WarpMultiplier > 1)
        {
            double step = Min(RemainingDT, 1.0);
            FPlanetOrbitSystem.ExternalAdvanceBy(step);
            FPlanetaryBodySampleDataSystem.Update();
            FKeplerWarpAdvanceSystem.ExternalAdvanceBy(step);
            FRocketFlightSampleDataSystem.CaptureKinematics();
            if (PlanetarySOIManager::Instance().Update())
            {
                // parent changed, recapture
                FKeplerWarpCaptureSystem.Update();
            }
            TimeWarpManager::Instance().ClampToAltitude();
            u32 NewWarpMultiplier = TimeWarpManager::Instance().CurrentTimeWarpMultiplier();

            if (NewWarpMultiplier == 1)
                break;

            RemainingDT -= step;

            if (NewWarpMultiplier != WarpMultiplier)
            {
                WarpMultiplier = NewWarpMultiplier;
                double NewInitialRemainingDT = TimeManager::GameplayDeltaTime() * WarpMultiplier;
                RemainingDT = RemainingDT * NewInitialRemainingDT / InitialRemainingDT;
                InitialRemainingDT = NewInitialRemainingDT;
            }
        }

        FFloatingOriginSystem.Update();
        FPhysicsSystem.ExternalSyncTransformsFromPhysics();
        FPlanetaryBodySampleDataSystem.Update();
        FRocketFlightSampleDataSystem.CapturePostPhysics();
    }
    else
    {
        SCOPED_PROFILE(OrbitalScenarioUpdater::GameplayUpdate::PhysicsAdvance);
        FKeplerWarpCaptureSystem.Update(); // exit edge clears FbActive
        FRocketStagingSystem.Update();
        FRocketMassSystem.Update();
        FPlanetOrbitSystem.Update();
        FPlanetaryBodySampleDataSystem.Update();
        FRocketFlightSampleDataSystem.CapturePreForce();
        PlanetarySOIManager::Instance().Update();
        FRocketFlightSampleDataSystem.CapturePreForceOrbit();
        FDebrisLifetimeSystem.Update();
        FRocketSteeringSystem.Update();
        FRocketThrustSystem.Update();
        FRocketSASSystem.Update();
        FRocketDragSystem.Update();
        FPlanetGravitySystem.Update();
        FPhysicsSystem.Update();
        FCoastEnergyCorrectionSystem.Update();
        FRocketFlightSampleDataSystem.CapturePostPhysics();
    }

    WorldManager::Instance().ProcessDestroyEntities();
    WorldManager::Instance().ProcessWithEntitiesCreation();

    if (PhysicsJointSpawner::HasInstance())
        PhysicsJointSpawner::Instance().Update();

    FRenderingSystem.Update();
}

void OrbitalScenarioUpdater::UIUpdate()
{
    MemoryCategoryScope scope(MemoryCategory::UI);
    OrbitalMousePolicyManager::Instance().Update();

    Rendering::ImGUI::SetImGuiContext(Rendering::RenderPassId::IMGUI_UI_PASS);
    FRocketUIController.Update();
    UI::RmlUiManager::Instance().Update();
}

void OrbitalScenarioUpdater::DebugRender()
{
#ifdef WITH_VISUAL_DEBUG
    MemoryCategoryScope scope(MemoryCategory::Render);
    {
        SCOPED_PROFILE(GameScenarioUpdater_DebugUpdate);
        Rendering::ImGUI::SetImGuiContext(Rendering::RenderPassId::IMGUI_DEBUG_PASS);
        DrawAdjustables();

        Rendering::DrawCommandBuffer* buffer = Rendering::BGFXRenderingBackend::Instance().CreateCommandBuffer(Rendering::RenderPassId::DEBUG_PASS);
        u32 camId = CameraManager::Instance().CreateCameraIFN("GameplayCamera");
        Camera* camera = CameraManager::Instance().GetCamera(camId);
        buffer->SetViewTranform(camera->GetWorldViewMatrix(), camera->GetProjectionMatrix(Rendering::GLFWDisplayWindowHandler::Instance().AspectRatio()));
        Rendering::MaterialInstanceHandle handle = Rendering::MaterialManager::CreateMaterialInstanceIFN("materials\\vertexcolormaterial.material");

        ADJUSTABLE_DEBUG_PARAMETER_BOOLEAN(showBGFXDebugs, false, "show debug", "Rendering");
        if (showBGFXDebugs)
        {
            bool dummy = showBGFXDebugs;
            Rendering::BGFXRenderingBackend::Instance().DrawStats(&dummy);
        }

        ADJUSTABLE_DEBUG_PARAMETER_BOOLEAN(showMemoryTracking, false, "Tracking Window", "Memory");
        if (showMemoryTracking)
        {
            bool dummy = showMemoryTracking;
            ImGUITools::DrawMemoryTrackerWindow(&dummy);
        }

        FRocketUIController.DrawDebug(buffer, handle);
        FRocketManeuverNodeSystem.DrawDebug(buffer, handle, FRocketTrajectoryDrawer.Polylines());
        FCameraMoverSystem.DrawDebug(buffer, handle);
        PlanetarySOIManager::Instance().DrawDebug(buffer, handle);
        if (OrbitalMousePolicyManager::HasInstance())
        {
            PlaceManeuverNodeMousePolicy* placeNode = OrbitalMousePolicyManager::Instance().GetMousePolicy<PlaceManeuverNodeMousePolicy>(MousePolicyType::PLACE_MANEUVER_NODE);
            if (placeNode != nullptr)
                placeNode->DrawDebug(buffer, handle);
        }

        buffer->Submit();
        buffer->clear();
        delete buffer;

        Physics::DrawDebugs();
    }
#endif
}

void OrbitalScenarioUpdater::Render()
{
    MemoryCategoryScope scope(MemoryCategory::Render);
    Rendering::GFXRepresentationManager::Instance().OnGameplayFrameEnded();
    Rendering::GFXRepresentationManager::Instance().Update(TimeManager::FrameStartTime());

    FCameraMoverSystem.Update();
    Rendering::GameRenderer::Instance().Render();

    ADJUSTABLE_DEBUG_PARAMETER_BOOLEAN(drawTrajectories, false, "Draw trajectories", "Orbital/Trajectories");
    const bool bShowTrajectories = FCameraMoverSystem.CameraMode() == ECameraMode::MAP_MODE || drawTrajectories;
    FPlanetOrbitDrawer.SetVisible(bShowTrajectories);
    FRocketTrajectoryDrawer.SetVisible(bShowTrajectories);
    // Always update so a hidden drawer drops the coast. Otherwise last frame's map polyline would keep steering SAS.
    FRocketTrajectoryDrawer.Update();
    if (bShowTrajectories)
    {
        FPlanetOrbitDrawer.Update();
        FPlanetOrbitDrawer.Submit();
        FRocketTrajectoryDrawer.Submit();
    }

    UI::RmlUiManager::Instance().Render();
    Rendering::FinalCombinePass::Instance().SetTextures(Rendering::GameRenderer::Instance().GetFinalTexture(), UI::RmlUiManager::Instance().GetTexture());
    Rendering::FinalCombinePass::Instance().Render();
}

void OrbitalScenarioUpdater::EndUpdate()
{
}
} // namespace ECSEngine
