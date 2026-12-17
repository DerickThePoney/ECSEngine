
#pragma once
#include "ECSCore/Module.h"
#include "ECSCore/ModuleTemplate.h"

namespace ECSEngine
{
class RocketPartAeroModuleTemplate : public ModuleTemplate
{
    DECLARE_MODULE_TEMPLATE(RocketPartAeroModule, RocketPartAeroModuleTemplate);

public:
    RocketPartAeroModuleTemplate()
        : ModuleTemplate()
    {
    }
    ~RocketPartAeroModuleTemplate() { }

    Module* CreateInstance(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) const override;

    SERIALIZE()
    {
        PROPERTYFIELD(AxialDragArea, 0.f);
        PROPERTYFIELD(BroadsideDragArea, 0.f);
        PROPERTYFIELD(CenterOfPressureOffset, vec3{ });
    }

    float AxialDragArea() const { return FAxialDragArea; }
    float BroadsideDragArea() const { return FBroadsideDragArea; }
    const vec3& CenterOfPressureOffset() const { return FCenterOfPressureOffset; }

protected:
    void VirtualDrawEditor() override;

private:
    float FAxialDragArea = 0.f;
    float FBroadsideDragArea = 0.f;
    vec3 FCenterOfPressureOffset;
};

class RocketPartAeroModule : public Module
{
    DECLARE_MODULE(RocketPartAeroModule);

    DECLARE_SAVELOAD_ABILITIES();

public:
    RocketPartAeroModule();
    ~RocketPartAeroModule();

    float AxialDragArea() const;
    float BroadsideDragArea() const;
    const vec3& CenterOfPressureOffset() const;
};

} // namespace ECSEngine
