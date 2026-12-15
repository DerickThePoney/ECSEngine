
#include "stdafx.h"

#include "PlayerControlledRocketModule.h"

#include "Common/SavingSystemImplementation.h"
#include "ECSCore/EntityTemplateManagerMethods.h"
#include "ECSCore/ModuleParameters.h"
#include "ECSCore/ModuleUtils.h"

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
}

IMPLEMENT_SAVELOAD_ABILITIES(PlayerControlledRocketModule);
template<typename Chunk, bool isWriting>
void PlayerControlledRocketModule::SaveLoad(Chunk& parChunk)
{
    parent_type::SaveLoad(parChunk);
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

} // namespace ECSEngine
