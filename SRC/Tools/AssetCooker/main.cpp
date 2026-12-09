#include "stdafx.h"

#include "Application/BaseApplication.h"
#include "Application/CommonLoaders.h"
#include "Application/SceneActionManagement.h"
#include "AssetCookerUpdater.h"
#include "Common/CallStack.h"
#include "Common/MainOptions.h"
#include "ECSCore/EntityTemplateManagerMethods.h"
#include "RenderingCore/GFXOperator.h"

int main(int argc, char** argv)
{
    struct StaticRegistryCleanup
    {
        ~StaticRegistryCleanup()
        {
            ECSEngine::EntityTemplateManagerMethods::Cleanup();
            ECSEngine::SceneActionManagement::DestroySceneActionManager();
            ECSEngine::Rendering::GFXOperatorDescriptorFactory::DestroyManager();
        }
    } staticRegistryCleanup;

    ECSEngine::CallStack::InitializeSymbols();
    ECSEngine::ReadMainCommandLine(argc, argv);
#ifndef COMPILE_FINAL
    ECSEngine::Options.NoDatapack = true;
#endif

    ECSEngine::BaseApplicationLayer app;

    if (!ECSEngine::InitialiseGlobalCache())
    {
        ECSEngine::DestroyGlobalCache();
        return -1;
    }

    try
    {
        app.AddNewLoader<ECSEngine::LoaderInitialiseCommonResources>();
        app.SetGameplayUpdater_StealOwnership(new ECSEngine::AssetCookerUpdaterWrapper());

        app.Initialise();
        app.RunMainLoop();
        app.Shutdown();
    }
    catch (std::exception& e)
    {
        std::cerr << "Unhandled exception!" << std::endl << e.what() << std::endl;
        return -1;
    }

    // destroy Resources
    ECSEngine::DestroyGlobalCache();

    ECSEngine::CallStack::CleanupSymbols();

    return 0;
}
