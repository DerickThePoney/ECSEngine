
#pragma once
#include "ECSCore/Module.h"
#include "ECSCore/ModuleTemplate.h"
#include "Math/Vector.h"

namespace ECSEngine
{
// Center of mass and velocity of one planet or moon, read once from its rigid body.
// Radius, gravity, and atmosphere stay on the modules that own them.
struct PlanetaryBodySample
{
    vec3 FPosition;
    vec3 FVelocity;
    bool FbValid = false;
};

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

    const PlanetaryBodySample& Sample() const { return FSample; }
    PlanetaryBodySample& Sample() { return FSample; }

private:
    PlanetaryBodySample FSample;
};

} // namespace ECSEngine
