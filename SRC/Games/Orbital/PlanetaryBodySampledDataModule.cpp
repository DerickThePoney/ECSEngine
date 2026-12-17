
#include "stdafx.h"

#include "PlanetaryBodySampledDataModule.h"

#include "Common/SavingSystemImplementation.h"
#include "ECSCore/EntityTemplateManagerMethods.h"
#include "ECSCore/ModuleUtils.h"

CEREAL_REGISTER_TYPE(ECSEngine::PlanetaryBodySampledDataModuleTemplate);
CEREAL_REGISTER_POLYMORPHIC_RELATION(ECSEngine::ModuleTemplate, ECSEngine::PlanetaryBodySampledDataModuleTemplate);

namespace ECSEngine
{
IMPLEMENT_MODULE_TEMPLATE(PlanetaryBodySampledDataModule, PlanetaryBodySampledDataModuleTemplate);

Module* PlanetaryBodySampledDataModuleTemplate::CreateInstance(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) const
{
    return NewModule<PlanetaryBodySampledDataModule>(this, parUnitId, parParameters);
}

void PlanetaryBodySampledDataModuleTemplate::VirtualDrawEditor()
{
}

IMPLEMENT_SAVELOAD_ABILITIES(PlanetaryBodySampledDataModule);
template<typename Chunk, bool isWriting>
void PlanetaryBodySampledDataModule::SaveLoad(Chunk& parChunk)
{
    parent_type::SaveLoad(parChunk);
}

PlanetaryBodySampledDataModule::PlanetaryBodySampledDataModule()
    : Module()
{
}

PlanetaryBodySampledDataModule::~PlanetaryBodySampledDataModule()
{
}

} // namespace ECSEngine
