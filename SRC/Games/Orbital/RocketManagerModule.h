
#pragma once
#include "Common/MemoryView.h"
#include "ECSCore/Module.h"
#include "ECSCore/ModuleTemplate.h"
#include "Math/Matrix.h"
#include "Physics/JointsConfig.h"
#include "Physics/PhysicsJointHandle.h"
#include "RocketPartRuntime.h"
#include "RocketRecipe.h"

namespace ECSEngine
{
class RocketManagerModuleTemplate : public ModuleTemplate
{
    DECLARE_MODULE_TEMPLATE(RocketManagerModule, RocketManagerModuleTemplate);

public:
    RocketManagerModuleTemplate()
        : ModuleTemplate()
    {
    }
    ~RocketManagerModuleTemplate() { }

    Module* CreateInstance(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) const override;

    SERIALIZE() { PROPERTYFIELD(RecipeName, std::string()); }

    const RocketRecipe& Recipe() const;
    void ValidateRecipe() const;

protected:
    void VirtualDrawEditor() override;
    void VirtualPostLoad() override;

private:
    std::string FRecipeName;
};

class RocketManagerModule : public Module
{
    DECLARE_MODULE(RocketManagerModule);

    DECLARE_SAVELOAD_ABILITIES();

public:
    RocketManagerModule();
    ~RocketManagerModule();

    const vec3& LastTurnGravity() const { return FLastTurnGravity; }
    void SetLastTurnGravity(const vec3& Gravity) { FLastTurnGravity = Gravity; }

    const EntityId& CurrentGravityTarget() const { return FCurrentGravityTarget; }
    void SetCurrentGravityTarget(const EntityId& Value);

    bool CoastEnergyHeld() const { return FbCoastEnergyHeld; }
    void SetCoastEnergyHeld(bool bValue) { FbCoastEnergyHeld = bValue; }

    double CoastSpecificEnergy() const { return FCoastSpecificEnergy; }
    void SetCoastSpecificEnergy(double Value) { FCoastSpecificEnergy = Value; }

    u32 ActivePartsSize() const { return FActive.FParts.size(); }
    const EntityId& ActivePartId(u32 Index) const;

    void ActiveEngines(std::vector<EntityId>& OutResult) const;
    void ActiveEngineJointHandles(std::vector<Physics::PhysicsJointHandle>& OutResult) const;
    const EntityId RootId() const;

    template<typename RigidbodyAccessor, typename EngineAccessor>
    bool Stage(const RigidbodyAccessor& Rigidbodies, EngineAccessor& Engines);

    i32 CurrentStagingGroupIndex() const { return FCurrentStagingGroupIndex; }

    bool EngineFiring() const { return FbEngineFiring; }
    void SetEngineFiring(bool bValue) { FbEngineFiring = bValue; }

    bool HasMatchedSpawnVelocity() const { return FbSpawnVelocityMatched; }
    void MarkSpawnVelocityMatched() { FbSpawnVelocityMatched = true; }

    template<typename RigidbodyAccessor>
    void SetPositionAndVelocityForAllPartsUsingOffsets(const RigidbodyAccessor& Rigidbodies,
          const vec3& CoMPosition,
          const vec3& CoMVelocity,
          const MemoryView<const vec3>& parts) const;

    template<typename RigidbodyAccessor>
    void ComputePartOffsetAndClearRotationVelocity(const RigidbodyAccessor& Rigidbodies, const vec3& CoMPosition, MemoryView<vec3>& parts) const;

    template<typename RigidbodyAccessor>
    bool ComputeActiveCenterOfMass(const RigidbodyAccessor& Rigidbodies, vec3& OutPosition, vec3* OutVelocity = nullptr, float* OutMass = nullptr) const;

    template<typename RigidbodyAccessor>
    bool ComputeActiveTotalMass(const RigidbodyAccessor& Rigidbodies, float& OutMass) const;

    // World inertia of the active group about StackCom. The center of mass is the caller's.
    template<typename RigidbodyAccessor>
    bool ComputeActiveInertiaTensor(const RigidbodyAccessor& Rigidbodies, const vec3& StackCom, mat3& OutInertia) const;

    template<typename RigidbodyAccessor>
    bool ComputeActiveDirectionalInertia(const RigidbodyAccessor& Rigidbodies, const vec3& Axis, float& OutInertia) const;

    template<typename EngineAccessor>
    bool ComputeActiveThrust(const EngineAccessor& Engines, float& OutThrust) const;

    template<typename RigidbodyAccessor>
    bool ApplyForceToAllActiveBodies(const RigidbodyAccessor& Rigidbodies, const vec3& Force, const bool bTreatAsAcceleration) const;

    template<typename RigidbodyAccessor>
    bool ApplyImpulseToAllActiveBodies(const RigidbodyAccessor& Rigidbodies, const vec3& Impulse, const bool bTreatAsVelocityChange) const;

private:
    template<typename RigidbodyAccessor>
    bool ComputeCenterOfMassInGroup(const RigidbodyAccessor& Rigidbodies, const RocketPartGroup& Group, vec3& OutPosition, vec3* OutVelocity, float* OutMass) const;

    template<typename RigidbodyAccessor>
    bool ComputeTotalMassInGroup(const RigidbodyAccessor& Rigidbodies, const RocketPartGroup& Group, float& OutMass) const;

    template<typename RigidbodyAccessor>
    bool ApplyForceToAllBodiesInGroup(const RigidbodyAccessor& Rigidbodies, const RocketPartGroup& Group, const vec3& Force, const bool bTreatAsAcceleration) const;

    template<typename RigidbodyAccessor>
    bool ApplyImpulseToAllBodiesInGroup(const RigidbodyAccessor& Rigidbodies, const RocketPartGroup& Group, const vec3& Impulse, const bool bTreatAsVelocityChange) const;

protected:
    void VirtualInit(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) override;

private:
    RocketPartGroup FActive;

    i32 FCurrentStagingGroupIndex = 0;

    vec3 FLastTurnGravity = vec3(0.f, -1.f, 0.f);

    EntityId FCurrentGravityTarget;

    double FCoastSpecificEnergy = 0;

    bool FbCoastEnergyHeld = false;
    bool FbEngineFiring = false;
    bool FbSpawnVelocityMatched = false;
};

} // namespace ECSEngine
