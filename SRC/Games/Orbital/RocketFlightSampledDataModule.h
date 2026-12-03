#pragma once
#include "ECSCore/EntityId.h"
#include "ECSCore/Module.h"
#include "ECSCore/ModuleTemplate.h"
#include "KeplerPropagator.h"
#include "Math/Matrix.h"
#include "Math/Quaternion.h"
#include "Math/Vector.h"
#include "Physics/PhysicsJointHandle.h"

#include <vector>

namespace ECSEngine
{
// One mass-weighted group. The active vessel uses it, and each debris group has its own.
struct RocketGroupSample
{
    vec3 FPosition;
    vec3 FVelocity;
    float FMass = 0.f;
    bool FbValid = false;
};

// One moment in the frame. Pre-force is the vessel before integration. Post-physics is the vessel after it.
// Mass, inertia, and the engine ids are copied into the post-physics phase. Position, velocity, and the orbit are recomputed.
struct RocketFlightPhaseSample
{
    RocketGroupSample FVessel;

    quat FRootOrientation = quat(0.f, 0.f, 0.f, 1.f);
    mat3 FInertiaWorld;
    bool FbInertiaValid = false;

    EntityId FActiveEngine;
    EntityId FActiveEngineFuelTank;
    Physics::PhysicsJointHandle FActiveEngineJoint;

    EntityId FParentId;
    float FAltitude = 0.f;
    float FDensity = 0.f;
    float FDynamicPressure = 0.f;

    KeplerPropagatorState FOrbit;
};

class RocketFlightSampledDataModuleTemplate : public ModuleTemplate
{
    DECLARE_MODULE_TEMPLATE(RocketFlightSampledDataModule, RocketFlightSampledDataModuleTemplate);

public:
    RocketFlightSampledDataModuleTemplate()
        : ModuleTemplate()
    {
    }
    ~RocketFlightSampledDataModuleTemplate() { }

    Module* CreateInstance(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) const override;

    SERIALIZE() { }

protected:
    void VirtualDrawEditor() override;
};

class RocketFlightSampledDataModule : public Module
{
    DECLARE_MODULE(RocketFlightSampledDataModule);

    DECLARE_SAVELOAD_ABILITIES();

public:
    RocketFlightSampledDataModule();
    ~RocketFlightSampledDataModule();

    const RocketFlightPhaseSample& PreForce() const { return FPreForce; }
    RocketFlightPhaseSample& PreForce() { return FPreForce; }

    const RocketFlightPhaseSample& PostPhysics() const { return FPostPhysics; }
    RocketFlightPhaseSample& PostPhysics() { return FPostPhysics; }

    // Parallel to RocketManagerModule debris. Pre-force only. The post-physics phase does not carry debris.
    const std::vector<RocketGroupSample>& Debris() const { return FDebris; }
    std::vector<RocketGroupSample>& Debris() { return FDebris; }

private:
    RocketFlightPhaseSample FPreForce;
    RocketFlightPhaseSample FPostPhysics;
    std::vector<RocketGroupSample> FDebris;
};

} // namespace ECSEngine
