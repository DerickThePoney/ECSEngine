
#include "stdafx.h"

#include "RocketFlightSampledDataModule.h"

#include "Common/SavingSystemImplementation.h"
#include "ECSCore/EntityTemplateManagerMethods.h"
#include "ECSCore/ModuleUtils.h"

CEREAL_REGISTER_TYPE(ECSEngine::RocketFlightSampledDataModuleTemplate);
CEREAL_REGISTER_POLYMORPHIC_RELATION(ECSEngine::ModuleTemplate, ECSEngine::RocketFlightSampledDataModuleTemplate);

namespace ECSEngine
{
IMPLEMENT_MODULE_TEMPLATE(RocketFlightSampledDataModule, RocketFlightSampledDataModuleTemplate);

Module* RocketFlightSampledDataModuleTemplate::CreateInstance(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) const
{
    return NewModule<RocketFlightSampledDataModule>(this, parUnitId, parParameters);
}

void RocketFlightSampledDataModuleTemplate::VirtualDrawEditor()
{
}

IMPLEMENT_SAVELOAD_ABILITIES(RocketFlightSampledDataModule);
template<typename Chunk, bool isWriting>
void RocketFlightSampledDataModule::SaveLoad(Chunk& parChunk)
{
    parent_type::SaveLoad(parChunk);
}

RocketFlightSampledDataModule::RocketFlightSampledDataModule()
    : Module()
{
}

RocketFlightSampledDataModule::~RocketFlightSampledDataModule()
{
}

} // namespace ECSEngine
