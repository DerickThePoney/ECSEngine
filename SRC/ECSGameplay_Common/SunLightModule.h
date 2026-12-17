
#pragma once
#include "ECSCore/Module.h"
#include "ECSCore/ModuleTemplate.h"

namespace ECSEngine
{
class SunLightModuleTemplate : public ModuleTemplate
{
    DECLARE_MODULE_TEMPLATE(SunLightModule, SunLightModuleTemplate);

public:
    SunLightModuleTemplate()
        : ModuleTemplate()
    {
    }
    ~SunLightModuleTemplate() { }

    Module* CreateInstance(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) const override;

    SERIALIZE()
    {
        PROPERTYFIELD(LightColor, vec4(1.f, 0.97f, 0.90f, 1.f));
        PROPERTYFIELD(AmbientColor, vec4(0.12f, 0.14f, 0.18f, 1.f));
        PROPERTYFIELD(Intensity, 0.85f);
        NAMEDPROPERTYFIELD("CastShadows", FbCastShadows, true);
    }

    const vec4& LightColor() const { return FLightColor; }
    const vec4& AmbientColor() const { return FAmbientColor; }
    float Intensity() const { return FIntensity; }
    bool CastShadows() const { return FbCastShadows; }

protected:
    void VirtualDrawEditor() override;

private:
    vec4 FLightColor = vec4(1.f, 0.97f, 0.90f, 1.f);
    vec4 FAmbientColor = vec4(0.12f, 0.14f, 0.18f, 1.f);
    float FIntensity = 0.85f;
    bool FbCastShadows = true;
};

class SunLightModule : public Module
{
    DECLARE_MODULE(SunLightModule);

    DECLARE_SAVELOAD_ABILITIES();

public:
    SunLightModule();
    ~SunLightModule();

protected:
    void VirtualInit(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters);
};

} // namespace ECSEngine
