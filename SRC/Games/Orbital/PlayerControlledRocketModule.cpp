
#include "stdafx.h"

#include "PlayerControlledRocketModule.h"

#include "Common/SavingSystemImplementation.h"
#include "ECSCore/ECSCorePropertyDrawer.h"
#include "ECSCore/EntityFactory.h"
#include "ECSCore/EntityTemplateManagerMethods.h"
#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/ModuleParameters.h"
#include "ECSCore/ModuleUtils.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "NozzleEngineModule.h"
#include "RocketManagerModule.h"

CEREAL_REGISTER_TYPE(ECSEngine::PlayerControlledRocketModuleTemplate);
CEREAL_REGISTER_POLYMORPHIC_RELATION(ECSEngine::ModuleTemplate, ECSEngine::PlayerControlledRocketModuleTemplate);

namespace ECSEngine
{
IMPLEMENT_MODULE_TEMPLATE(PlayerControlledRocketModule, PlayerControlledRocketModuleTemplate);

Module* PlayerControlledRocketModuleTemplate::CreateInstance(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) const
{
    return NewModule<PlayerControlledRocketModule>(this, parUnitId, parParameters);
}

void PlayerControlledRocketModuleTemplate::VirtualDrawEditor()
{
    const auto OldTemplateCamera = FRocketCameraMoverTemplateName;
    EDITOR_PROPERTY_ENTITY_TEMPLATE("Rocket Camera Mover", FRocketCameraMoverTemplate, FRocketCameraMoverTemplateName);
    if (FRocketCameraMoverTemplateName != OldTemplateCamera)
    {
        FRocketCameraMoverTemplate = EntityTemplateManager::Instance().GetEntityTemplate(FRocketCameraMoverTemplateName);
    }
}

void PlayerControlledRocketModuleTemplate::VirtualPostLoad()
{
    FRocketCameraMoverTemplate = EntityTemplateManager::Instance().GetEntityTemplate(FRocketCameraMoverTemplateName);
}

IMPLEMENT_SAVELOAD_ABILITIES(PlayerControlledRocketModule);
template<typename Chunk, bool isWriting>
void PlayerControlledRocketModule::SaveLoad(Chunk& parChunk)
{
    parent_type::SaveLoad(parChunk);

    parChunk & FControlledRocket;
}

PlayerControlledRocketModule::PlayerControlledRocketModule()
    : Module()
{
}

PlayerControlledRocketModule::~PlayerControlledRocketModule()
{
}

void PlayerControlledRocketModule::VirtualInit(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters)
{
    parent_type::VirtualInit(parUnitId, parParameters);

    FControlledRocket = parParameters.Get_IFP<ModuleParameters::TargetId>(EntityId());
    AssertRelease(FControlledRocket.Valid());

    const PlayerControlledRocketModuleTemplate* moduleTemplate = Template<PlayerControlledRocketModuleTemplate>();

    // Create camera mover template
    ModuleParameters::ParameterContainer CamContainer = parParameters;
    CamContainer.Set<ModuleParameters::TargetId>(FControlledRocket);
    EntityFactory::RequestCreateEntity(moduleTemplate->GetRocketCameraMoverTemplate(), CamContainer);
}

void PlayerControlledRocketModule::SetRocketThrottle(const float Value)
{
    FRocketThrottle = Clamp01(Value);
}

void PlayerControlledRocketModule::SetSASActivated(const bool Value)
{
    FWasSASActivated = FSASActivated;
    FSASActivated = Value;
    if (FWasSASActivated && !FSASActivated)
    {
        ClearSASTarget();
    }
}

void PlayerControlledRocketModule::SetSASTarget(const quat& Target)
{
    FSASTarget = Target;
    FHasSASTarget = true;
}

template<typename RocketManagerAccessor, typename RigidbodyAccessor, typename EngineAccessor>
bool PlayerControlledRocketModule::Stage(RocketManagerAccessor& RocketManagers, const RigidbodyAccessor& Rigidbodies, EngineAccessor& Engines)
{
    if (!FbWantsStaging)
        return false;

    FbWantsStaging = false;
    RocketManagerModule* rocketManager = RocketManagers[ControlledRocket()];
    AssertRelease(rocketManager != nullptr);

    return rocketManager->Stage(Rigidbodies, Engines);
}

template bool PlayerControlledRocketModule::Stage<ModuleAccessor<RocketManagerModule>, ModuleAccessor<RigidbodyModule>, ModuleAccessor<NozzleEngineModule>>(
      ModuleAccessor<RocketManagerModule>&,
      const ModuleAccessor<RigidbodyModule>&,
      ModuleAccessor<NozzleEngineModule>&);

} // namespace ECSEngine
