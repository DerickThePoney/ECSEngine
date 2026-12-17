
#pragma once
#include "ECSCore/Module.h"
#include "ECSCore/ModuleTemplate.h"
#include "ManeuverNode.h"

namespace ECSEngine
{
class PlayerControlledRocketModuleTemplate : public ModuleTemplate
{
    DECLARE_MODULE_TEMPLATE(PlayerControlledRocketModule, PlayerControlledRocketModuleTemplate);

public:
    PlayerControlledRocketModuleTemplate()
        : ModuleTemplate()
    {
    }
    ~PlayerControlledRocketModuleTemplate() { }

    Module* CreateInstance(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) const override;

    SERIALIZE() { PROPERTYFIELD(RocketCameraMoverTemplateName, ""); }

    const EntityTemplate* GetRocketCameraMoverTemplate() const { return FRocketCameraMoverTemplate; }

protected:
    void VirtualDrawEditor() override;
    void VirtualPostLoad() override;

private:
    std::string FRocketCameraMoverTemplateName;
    const EntityTemplate* FRocketCameraMoverTemplate = nullptr;
};

enum class ESASMode : u8
{
    STABILITY,
    PROGRADE,
    RETROGRADE,
    RADIALOUT,
    RADIALIN,
    NORMAL,
    ANTINORMAL,
    MANEUVER_TARGET
};

class PlayerControlledRocketModule : public Module
{
    DECLARE_MODULE(PlayerControlledRocketModule);

    DECLARE_SAVELOAD_ABILITIES();

public:
    PlayerControlledRocketModule();
    ~PlayerControlledRocketModule();

protected:
    void VirtualInit(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) override;

public:
    const EntityId& ControlledRocket() const { return FControlledRocket; }

    bool SASActivated() const { return FSASActivated; }
    bool WasSASActivated() const { return FWasSASActivated; }
    void SetSASActivated(const bool Value);

    bool HasSASTarget() const { return FHasSASTarget; }
    const quat& SASTarget() const { return FSASTarget; }
    void ClearSASTarget() { FHasSASTarget = false; }
    void SetSASTarget(const quat& Target);

    ESASMode SASMode() const { return FSASMode; }
    void SetSASMode(const ESASMode mode)
    {
        if (FSASMode == mode)
            return;
        FSASMode = mode;
        ClearSASTarget();
    }

    const bool EngineFiring() const { return FRocketThrottle > 0.f; }
    float RocketThrottle() const { return FRocketThrottle; }
    void SetRocketThrottle(const float Value);

    const bool IsSteering() const { return FIsSteering; }
    void SetIsSteering(const bool Value) { FIsSteering = Value; }

    const vec3& TargetSteeringAngle() const { return FTargetSteeringAngle; }
    void SetTargetSteeringAngle(const vec3& Value) { FTargetSteeringAngle = Value; }

    const ManeuverNode& GetManeuverNode() const { return FManeuverNode; }
    ManeuverNode& GetManeuverNode() { return FManeuverNode; }

    bool WantsStaging() const { return FbWantsStaging; }
    void SetStaging(bool Value) { FbWantsStaging = Value; }

    template<typename RocketManagerAccessor, typename RigidbodyAccessor, typename EngineAccessor>
    bool Stage(RocketManagerAccessor& RocketManagers, const RigidbodyAccessor& Rigidbodies, EngineAccessor& Engines);

private:
    ManeuverNode FManeuverNode;

    EntityId FControlledRocket;

    vec3 FTargetSteeringAngle;

    float FRocketThrottle = 0.f;

    quat FSASTarget;
    ESASMode FSASMode = ESASMode::STABILITY;

    bool FSASActivated = false;
    bool FWasSASActivated = false;
    bool FHasSASTarget = false;
    bool FIsSteering = false;
    bool FbWantsStaging = false;
};

} // namespace ECSEngine
