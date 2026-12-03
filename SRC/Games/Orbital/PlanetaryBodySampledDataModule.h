
#pragma once
#include "ECSCore/Module.h"
#include "ECSCore/ModuleTemplate.h"

namespace ECSEngine
{
class PlanetaryBodySampledDataModuleTemplate : public ModuleTemplate
{
    DECLARE_MODULE_TEMPLATE(PlanetaryBodySampledDataModule, PlanetaryBodySampledDataModuleTemplate);

public:
    PlanetaryBodySampledDataModuleTemplate()
        : ModuleTemplate()
    {
    }
    ~PlanetaryBodySampledDataModuleTemplate() { }

    Module* CreateInstance(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) const override;

    SERIALIZE() { }

protected:
    void VirtualDrawEditor() override;
};

class PlanetaryBodySampledDataModule : public Module
{
    DECLARE_MODULE(PlanetaryBodySampledDataModule);

    DECLARE_SAVELOAD_ABILITIES();

public:
    PlanetaryBodySampledDataModule();
    ~PlanetaryBodySampledDataModule();
};

} // namespace ECSEngine
