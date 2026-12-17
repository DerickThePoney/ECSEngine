
#include "stdafx.h"

#include "RocketPartAeroModule.h"

#include "Common/SavingSystemImplementation.h"
#include "ECSCore/EntityTemplateManagerMethods.h"
#include "ECSCore/ModuleUtils.h"

CEREAL_REGISTER_TYPE(ECSEngine::RocketPartAeroModuleTemplate);
CEREAL_REGISTER_POLYMORPHIC_RELATION(ECSEngine::ModuleTemplate, ECSEngine::RocketPartAeroModuleTemplate);

namespace ECSEngine
{
IMPLEMENT_MODULE_TEMPLATE(RocketPartAeroModule, RocketPartAeroModuleTemplate);

Module* RocketPartAeroModuleTemplate::CreateInstance(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) const
{
    return NewModule<RocketPartAeroModule>(this, parUnitId, parParameters);
}

void RocketPartAeroModuleTemplate::VirtualDrawEditor()
{
    EDITOR_PROPERTY_SIMPLE("Axial Drag Area", FAxialDragArea);
    if (FAxialDragArea < 0.f)
    {
        FAxialDragArea = 0.f;
    }

    EDITOR_PROPERTY_SIMPLE("Broadside Drag Area", FBroadsideDragArea);
    if (FBroadsideDragArea < 0.f)
    {
        FBroadsideDragArea = 0.f;
    }

    EDITOR_PROPERTY_SIMPLE("Center of pressure offset", FCenterOfPressureOffset);
}

IMPLEMENT_SAVELOAD_ABILITIES(RocketPartAeroModule);
template<typename Chunk, bool isWriting>
void RocketPartAeroModule::SaveLoad(Chunk& parChunk)
{
    parent_type::SaveLoad(parChunk);
}

RocketPartAeroModule::RocketPartAeroModule()
    : Module()
{
}

RocketPartAeroModule::~RocketPartAeroModule()
{
}

float RocketPartAeroModule::AxialDragArea() const
{
    const RocketPartAeroModuleTemplate* const Temp = Template<RocketPartAeroModuleTemplate>();
    return Temp->AxialDragArea();
}

float RocketPartAeroModule::BroadsideDragArea() const
{
    const RocketPartAeroModuleTemplate* const Temp = Template<RocketPartAeroModuleTemplate>();
    return Temp->BroadsideDragArea();
}

const vec3& RocketPartAeroModule::CenterOfPressureOffset() const
{
    const RocketPartAeroModuleTemplate* const Temp = Template<RocketPartAeroModuleTemplate>();
    return Temp->CenterOfPressureOffset();
}

} // namespace ECSEngine
