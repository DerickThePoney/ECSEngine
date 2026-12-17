
#include "stdafx.h"

#include "SunLightModule.h"

#include "Common/SavingSystemImplementation.h"
#include "ECSCore/EntityTemplateManagerMethods.h"
#include "ECSCore/ModuleParameters.h"
#include "ECSCore/ModuleUtils.h"
#include "RenderingCore/LightManager.h"

CEREAL_REGISTER_TYPE(ECSEngine::SunLightModuleTemplate);
CEREAL_REGISTER_POLYMORPHIC_RELATION(ECSEngine::ModuleTemplate, ECSEngine::SunLightModuleTemplate);

namespace ECSEngine
{
IMPLEMENT_MODULE_TEMPLATE(SunLightModule, SunLightModuleTemplate);

Module* SunLightModuleTemplate::CreateInstance(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) const
{
    return NewModule<SunLightModule>(this, parUnitId, parParameters);
}

void SunLightModuleTemplate::VirtualDrawEditor()
{
    EDITOR_PROPERTY_COLOR("Light color", FLightColor);
    EDITOR_PROPERTY_COLOR("Ambient color", FAmbientColor);
    EDITOR_PROPERTY_SIMPLE("Intensity", FIntensity);
    EDITOR_PROPERTY_BOOL("Cast shadows", FbCastShadows);
}

IMPLEMENT_SAVELOAD_ABILITIES(SunLightModule);
template<typename Chunk, bool isWriting>
void SunLightModule::SaveLoad(Chunk& parChunk)
{
    parent_type::SaveLoad(parChunk);
}

SunLightModule::SunLightModule()
    : Module()
{
}

SunLightModule::~SunLightModule()
{
}

void SunLightModule::VirtualInit(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters)
{
    parent_type::VirtualInit(parUnitId, parParameters);

    const SunLightModuleTemplate* const Temp = Template<SunLightModuleTemplate>();
    vec3 position = parParameters.Get_IFP<ModuleParameters::Position>(vec3(0.f));
    Rendering::LightManager::SetupSunLight(vec4::MakeHomogeneousPositionVec4(position), Temp->LightColor(), Temp->AmbientColor(), Temp->Intensity(), Temp->CastShadows());
}

} // namespace ECSEngine
