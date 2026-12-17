#pragma once
#include "Common/RenderingHandles.h"
#include "ECSCore/Module.h"
#include "ECSCore/ModuleTemplate.h"

namespace ECSEngine
{
class ApparenceModuleTemplate : public ModuleTemplate
{
    DECLARE_MODULE_TEMPLATE(ApparenceModule, ApparenceModuleTemplate);

public:
    ApparenceModuleTemplate()
        : ModuleTemplate()
    {
    }

    virtual ~ApparenceModuleTemplate() { }

    virtual Module* CreateInstance(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) const override;

    const std::string& GFXRepresentationDescriptorName() const { return FGFXRepresentationDescriptorName; }
    bool IsSelectable() const { return FIsSelectable; }
    float MaxRenderDistance() const { return FMaxRenderDistance; }

    template<class Archive>
    void serialize(Archive& ar)
    {
        PROPERTYFIELD(GFXRepresentationDescriptorName, "");
        PROPERTYFIELD(MaxRenderDistance, -1.f);
        PROPERTYFIELD(IsSelectable, true);
    }

protected:
    virtual void VirtualDrawEditor() override;

private:
    std::string FGFXRepresentationDescriptorName;

    float FMaxRenderDistance = -1.f;

    bool FIsSelectable = true;
};

namespace Rendering
{
class GFXRepresentationProxy;
}

class ApparenceModule final : public Module
{
    DECLARE_MODULE(ApparenceModule);

    DECLARE_SAVELOAD_ABILITIES();

public:
    ApparenceModule();
    ~ApparenceModule() { }

    Rendering::GFXRepresentationProxy* Proxy() const { return FProxy; }

protected:
    void VirtualInit(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) override;
    void VirtualDeinit() override;
    void VirtualOnLoaded() override;

private:
    void InitGFXProxy(const vec3& parPosition, const quat& parOrientation);

private:
    Rendering::GFXRepresentationProxy* FProxy = nullptr;
};
} // namespace ECSEngine
