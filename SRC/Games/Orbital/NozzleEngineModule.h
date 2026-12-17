
#pragma once
#include "ECSCore/Module.h"
#include "ECSCore/ModuleTemplate.h"

namespace ECSEngine
{
class NozzleEngineModuleTemplate : public ModuleTemplate
{
    DECLARE_MODULE_TEMPLATE(NozzleEngineModule, NozzleEngineModuleTemplate);

public:
    NozzleEngineModuleTemplate()
        : ModuleTemplate()
    {
    }
    ~NozzleEngineModuleTemplate() { }

    Module* CreateInstance(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) const override;

    SERIALIZE()
    {
        PROPERTYFIELD(MaxThrust, 0.f);
        PROPERTYFIELD(ISP, 0.f);
        PROPERTYFIELD(OffOnBoosters, false);
    }

    float MaxThrust() const { return FMaxThrust; }
    float ISP() const { return FISP; }
    bool OffOnBoosters() const { return FOffOnBoosters; }

protected:
    void VirtualDrawEditor() override;

    float FMaxThrust = 0.f;
    float FISP = 0.f;
    bool FOffOnBoosters = false;
};

class NozzleEngineModule : public Module
{
    DECLARE_MODULE(NozzleEngineModule);

    DECLARE_SAVELOAD_ABILITIES();

public:
    NozzleEngineModule();
    ~NozzleEngineModule();

    float MaxThrust() const;
    float ISP() const;
    bool OffOnBoosters() const;

    float FuelFlow() const;

    const EntityId& AssociatedFuelTank() const { return FAssociatedFuelTank; }

    float Throttle() const { return FThrottle; }
    void SetThrottle(float Value);

    bool IsActivated() const { return FbActivated; }
    void Activate();

    const vec3& PropulsionApplied() const { return FPropulsionAppliedThisFrame; }
    void SetPropulsionApplied(const vec3& Value) { FPropulsionAppliedThisFrame = Value; }

protected:
    void VirtualInit(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) override;

private:
    EntityId FAssociatedFuelTank;
    vec3 FPropulsionAppliedThisFrame;
    float FThrottle = 0.f;
    bool FbActivated = false;
};

} // namespace ECSEngine
