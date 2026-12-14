
#include "stdafx.h"

#include "RocketManagerModule.h"

#include "Common/SavingSystemImplementation.h"
#include "Common/TimeManager.h"
#include "ECSCore/ECSCorePropertyDrawer.h"
#include "ECSCore/EntityFactory.h"
#include "ECSCore/EntityTemplate.h"
#include "ECSCore/EntityTemplateManagerMethods.h"
#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/ModuleParameters.h"
#include "ECSCore/ModuleUtils.h"
#include "ECSGameplay_Common/PhysicsJointSpawner.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "FuelTankModule.h"
#include "NozzleEngineModule.h"
#include "Physics/PhysicsAPI.h"

CEREAL_REGISTER_TYPE(ECSEngine::RocketManagerModuleTemplate);
CEREAL_REGISTER_POLYMORPHIC_RELATION(ECSEngine::ModuleTemplate, ECSEngine::RocketManagerModuleTemplate);

namespace ECSEngine
{
IMPLEMENT_MODULE_TEMPLATE(RocketManagerModule, RocketManagerModuleTemplate);

Module* RocketManagerModuleTemplate::CreateInstance(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters) const
{
    return NewModule<RocketManagerModule>(this, parUnitId, parParameters);
}

void RocketManagerModuleTemplate::VirtualDrawEditor()
{
    if (ImGui::CollapsingHeader("Rocket recipe"))
    {
        FRecipe.DrawInEditor();
    }

    const auto OldTemplateCamera = FRocketCameraMoverTemplateName;
    EDITOR_PROPERTY_ENTITY_TEMPLATE("Rocket Camera Mover", FRocketCameraMoverTemplate, FRocketCameraMoverTemplateName);
    if (FRocketCameraMoverTemplateName != OldTemplateCamera)
    {
        FRocketCameraMoverTemplate = EntityTemplateManager::Instance().GetEntityTemplate(FRocketCameraMoverTemplateName);
    }

    EDITOR_PROPERTY_SIMPLE("Debris max lifetime", FDebrisMaxLifetime);
    EDITOR_PROPERTY_SIMPLE("Debris cull radius", FDebrisCullRadius);
}

namespace
{
bool PartReaches(const std::vector<RocketPartRecipe>& parts, i32 start, i32 target)
{
    i32 current = start;
    while (current >= 0 && static_cast<size_t>(current) < parts.size())
    {
        if (current == target)
            return true;

        const i32 parent = parts[current].FParentIndex;
        if (parent >= current)
            return false;

        current = parent;
    }
    return false;
}

void MarkDroppedSubtree(const std::vector<RocketPartRecipe>& parts, u32 root, std::vector<bool>& dropped)
{
    forrange(i, 0, parts.size())
    {
        if (PartReaches(parts, static_cast<i32>(i), static_cast<i32>(root)))
            dropped[i] = true;
    }
}

i32 FindPartSlot(const RocketPartGroup& group, i32 recipeIndex)
{
    forrange(i, 0, group.FParts.size())
    {
        if (group.FParts[i].FRecipeIndex == recipeIndex)
            return static_cast<i32>(i);
    }
    return -1;
}

bool LivePartReaches(const RocketPartGroup& group, i32 startRecipe, i32 targetRecipe)
{
    i32 current = startRecipe;
    while (current >= 0)
    {
        if (current == targetRecipe)
            return true;

        const i32 slot = FindPartSlot(group, current);
        if (slot < 0)
            return false;

        const i32 parent = group.FParts[slot].FParent;
        if (parent >= current)
            return false;

        current = parent;
    }
    return false;
}
} // namespace

void RocketManagerModuleTemplate::VirtualPostLoad()
{
    FRocketCameraMoverTemplate = EntityTemplateManager::Instance().GetEntityTemplate(FRocketCameraMoverTemplateName);

    FRecipe.FetchEntityTemplates();

    const std::vector<RocketPartRecipe>& parts = FRecipe.FRocketPartRecipes;
    forrange(i, 0, parts.size())
    {
        const RocketPartRecipe& part = parts[i];
        AssertReleaseMsg(part.FEntityTemplate != nullptr, std::format("Rocket part {} has no entity template", i).c_str());
        if (part.FEntityTemplate == nullptr)
            continue;

        if (i == 0)
        {
            AssertReleaseMsg(part.FJointType == ERocketPartJoint::NONE, "Rocket part 0 must have no joint");
            AssertReleaseMsg(part.FParentIndex == -1, "Rocket part 0 must have no parent");
        }
        else
        {
            AssertReleaseMsg(part.FJointType != ERocketPartJoint::NONE, std::format("Rocket part {} must have a joint", i).c_str());
            const bool bParentInRange = part.FParentIndex >= 0 && part.FParentIndex < i;
            AssertReleaseMsg(bParentInRange, std::format("Rocket part {} parent index is out of range", i).c_str());
        }

        if (part.FRole == ERocketPartRole::ENGINE)
        {
            AssertReleaseMsg(part.FEntityTemplate->HasModule<NozzleEngineModule>(), std::format("Rocket part {} is an engine without a NozzleEngineModule", i).c_str());

            const bool bTankIndexInRange = part.FFuelTankIndex >= 0 && static_cast<size_t>(part.FFuelTankIndex) < parts.size();
            AssertReleaseMsg(bTankIndexInRange, std::format("Rocket part {} fuel tank index is out of range", i).c_str());
            if (bTankIndexInRange)
            {
                AssertReleaseMsg(parts[part.FFuelTankIndex].FRole == ERocketPartRole::FUEL_TANK, std::format("Rocket part {} does not drain a fuel tank", i).c_str());
                AssertReleaseMsg(PartReaches(parts, static_cast<i32>(i), part.FFuelTankIndex), std::format("Rocket part {} fuel tank is not an ancestor", i).c_str());
            }
        }
        else if (part.FRole == ERocketPartRole::FUEL_TANK)
        {
            AssertReleaseMsg(part.FEntityTemplate->HasModule<FuelTankModule>(), std::format("Rocket part {} is a fuel tank without a FuelTankModule", i).c_str());
        }

        if (part.FbDecoupler)
        {
            AssertReleaseMsg(i > 0, "Rocket part 0 cannot be a decoupler");
            const Physics::JointConfig& joint = (part.FJointType == ERocketPartJoint::WELD) ? part.FWeldConfig.FCommon : part.FBallConfig.FCommon;
            AssertReleaseMsg(joint.FAnchorALocal != joint.FAnchorBLocal, std::format("Rocket part {} decoupler anchors are coincident", i).c_str());
        }
    }

    std::vector<bool> dropped(parts.size(), false);
    const std::vector<StagingGroup>& groups = FRecipe.FStagingGroups;
    forrange(groupIndex, 0, groups.size())
    {
        const StagingGroup& group = groups[groupIndex];
        forrange(engineSlot, 0, group.FEnginesToActivate.size())
        {
            const u32 engineIndex = group.FEnginesToActivate[engineSlot];
            const bool bInRange = engineIndex < parts.size();
            AssertReleaseMsg(bInRange, std::format("Rocket staging group {} engine index is out of range", groupIndex).c_str());
            if (!bInRange)
                continue;

            AssertReleaseMsg(parts[engineIndex].FRole == ERocketPartRole::ENGINE, std::format("Rocket staging group {} part {} is not an engine", groupIndex, engineIndex).c_str());
            AssertReleaseMsg(!dropped[engineIndex], std::format("Rocket staging group {} activates engine {} which has already left", groupIndex, engineIndex).c_str());
        }

        forrange(decoupleSlot, 0, group.FPartsToDecouple.size())
        {
            const u32 decoupleIndex = group.FPartsToDecouple[decoupleSlot];
            const bool bInRange = decoupleIndex < parts.size();
            AssertReleaseMsg(bInRange, std::format("Rocket staging group {} decoupler index is out of range", groupIndex).c_str());
            if (!bInRange)
                continue;

            AssertReleaseMsg(parts[decoupleIndex].FbDecoupler, std::format("Rocket staging group {} part {} is not a decoupler", groupIndex, decoupleIndex).c_str());
            AssertReleaseMsg(!dropped[decoupleIndex], std::format("Rocket staging group {} decouples part {} which has already left", groupIndex, decoupleIndex).c_str());
            MarkDroppedSubtree(parts, decoupleIndex, dropped);
        }
    }
}

IMPLEMENT_SAVELOAD_ABILITIES(RocketManagerModule);
template<typename Chunk, bool isWriting>
void RocketManagerModule::SaveLoad(Chunk& parChunk)
{
    parent_type::SaveLoad(parChunk);
}

RocketManagerModule::RocketManagerModule()
    : Module()
{
}

RocketManagerModule::~RocketManagerModule()
{
}

void RocketManagerModule::SetCurrentGravityTarget(const EntityId& Value)
{
    if (FCurrentGravityTarget == Value)
        return;

    FCurrentGravityTarget = Value;
    FbCoastEnergyHeld = false;
}

float RocketManagerModule::DebrisMaxLifetime() const
{
    const RocketManagerModuleTemplate* const Temp = Template<RocketManagerModuleTemplate>();
    return Temp->DebrisMaxLifetime();
}

float RocketManagerModule::DebrisCullRadius() const
{
    const RocketManagerModuleTemplate* const Temp = Template<RocketManagerModuleTemplate>();
    return Temp->DebrisCullRadius();
}

const EntityId& RocketManagerModule::ActivePartId(u32 Index) const
{
    AssertRelease(Index < FActive.FParts.size());
    return FActive.FParts[Index].FId;
}

const EntityId RocketManagerModule::ActiveEngine() const
{
    i32 EngineIndex = ActiveEnginePartIndex();
    if (EngineIndex == -1)
        return EntityId();

    return FActive.FParts[EngineIndex].FId;
}

const EntityId RocketManagerModule::ActiveEngineFuelTank() const
{
    i32 EngineIndex = ActiveEnginePartIndex();
    if (EngineIndex == -1)
        return EntityId();

    const i32 tankSlot = FindPartSlot(FActive, FActive.FParts[EngineIndex].FFuelTankIndex);
    AssertRelease(tankSlot >= 0);
    return FActive.FParts[tankSlot].FId;
}

const Physics::PhysicsJointHandle RocketManagerModule::ActiveEngineJointHandle() const
{
    i32 EngineIndex = ActiveEnginePartIndex();
    if (EngineIndex == -1)
        return Physics::PhysicsJointHandle();

    return FActive.FParts[EngineIndex].FJointHandle;
}

const EntityId RocketManagerModule::RootId() const
{
    AssertRelease(FActive.FParts.size() > 0);
    return FActive.FParts[0].FId;
}

const EntityId RocketManagerModule::RootIdForDebrisIndex(u32 Index) const
{
    AssertRelease(FDebris.size() > Index);
    AssertRelease(FDebris[Index].FDebrisParts.FParts.size() > 0);
    return FDebris[Index].FDebrisParts.FParts[0].FId;
}

void RocketManagerModule::IncrementDebrisLifetime(const float DT)
{
    foreachitem(debris, FDebris)
    {
        debris.FLifetime += DT;
    }
}

float RocketManagerModule::LifetimeForDebrisIndex(u32 Index) const
{
    AssertRelease(FDebris.size() > Index);
    return FDebris[Index].FLifetime;
}

void RocketManagerModule::KillDebris(u32 Index)
{
    AssertRelease(FDebris.size() > Index);

    foreachitem(debrisPart, FDebris[Index].FDebrisParts.FParts)
    {
        EntityFactory::MarkEntityAsDead(debrisPart.FId);
    }
    FDebris.erase(FDebris.begin() + Index);
}

void RocketManagerModule::KillAllDebris()
{
    foreachitem(debris, FDebris)
    {
        foreachitem(debrisPart, debris.FDebrisParts.FParts)
        {
            EntityFactory::MarkEntityAsDead(debrisPart.FId);
        }
    }
    FDebris.clear();
}

u32 RocketManagerModule::DebrisPartSize(u32 Index) const
{
    AssertRelease(Index < FDebris.size());
    return FDebris[Index].FDebrisParts.FParts.size();
}

const EntityId& RocketManagerModule::DebrisPartId(u32 DebrisIndex, u32 PartIndex) const
{
    AssertRelease(DebrisIndex < FDebris.size());
    AssertRelease(PartIndex < FDebris[DebrisIndex].FDebrisParts.FParts.size());
    return FDebris[DebrisIndex].FDebrisParts.FParts[PartIndex].FId;
}

template<typename RigidbodyAccessor, typename EngineAccessor>
bool RocketManagerModule::Stage(const RigidbodyAccessor& Rigidbodies, EngineAccessor& Engines)
{
    if (!FbWantsStaging)
        return false;

    FbWantsStaging = false;

    const RocketManagerModuleTemplate* moduleTemplate = Template<RocketManagerModuleTemplate>();

    if (FCurrentStagingGroupIndex >= moduleTemplate->Recipe().FStagingGroups.size())
        return false;

    const StagingGroup& CurrentStage = moduleTemplate->Recipe().FStagingGroups[FCurrentStagingGroupIndex];
    foreachitemconst(engine, CurrentStage.FEnginesToActivate)
    {
        const i32 engineSlot = FindPartSlot(FActive, static_cast<i32>(engine));
        AssertRelease(engineSlot >= 0);
        NozzleEngineModule* engineModule = Engines[FActive.FParts[engineSlot].FId];
        AssertRelease(engineModule != nullptr);

        engineModule->Activate();
    }

    vec3 ActivePartsSeparationVelocity(0.f);
    foreachitemconst(decoupler, CurrentStage.FPartsToDecouple)
    {
        const i32 decouplerSlot = FindPartSlot(FActive, static_cast<i32>(decoupler));
        AssertRelease(decouplerSlot >= 0);
        const i32 parentSlot = FindPartSlot(FActive, FActive.FParts[decouplerSlot].FParent);
        AssertRelease(parentSlot >= 0);
        const RigidbodyModule* RootBody = Rigidbodies[FActive.FParts[parentSlot].FId];
        AssertRelease(RootBody != nullptr);
        quat Orientation;
        if (!Physics::GetBodyOrientation(RootBody->BodyHandle(), Orientation))
            return false;

        vec3 SeparationDirection;
        const RocketPartRecipe& partRecipe = moduleTemplate->Recipe().FRocketPartRecipes[decoupler];
        switch (partRecipe.FJointType)
        {
        case ERocketPartJoint::BALL:
            SeparationDirection = partRecipe.FBallConfig.FCommon.FAnchorALocal - partRecipe.FBallConfig.FCommon.FAnchorBLocal;
            break;
        case ERocketPartJoint::WELD:
            SeparationDirection = partRecipe.FWeldConfig.FCommon.FAnchorALocal - partRecipe.FWeldConfig.FCommon.FAnchorBLocal;
            break;
        case ERocketPartJoint::NONE:
            AssertNotReached();
        }

        SeparationDirection = ((mat4)Orientation * vec4::MakeHomogeneousDirectionVec4(Normalize(SeparationDirection))).xyz();

        Debris& newDebrisGroup = FDebris.emplace_back();
        std::vector<RocketPart> remaining;
        remaining.reserve(FActive.FParts.size());
        forrange(i, 0, FActive.FParts.size())
        {
            RocketPart& part = FActive.FParts[i];
            if (LivePartReaches(FActive, part.FRecipeIndex, static_cast<i32>(decoupler)))
                newDebrisGroup.FDebrisParts.FParts.push_back(part);
            else
                remaining.push_back(part);
        }
        FActive.FParts.swap(remaining);

        const i32 debrisRoot = FindPartSlot(newDebrisGroup.FDebrisParts, static_cast<i32>(decoupler));
        AssertRelease(debrisRoot >= 0);
        RocketPart& RootDebrisPart = newDebrisGroup.FDebrisParts.FParts[debrisRoot];
        RootDebrisPart.FParent = -1;
        foreachitem(part, newDebrisGroup.FDebrisParts.FParts) part.RefreshCb();
        foreachitem(part, FActive.FParts) part.RefreshCb();

        // Destroy the joint
        Physics::DestroyJoint(RootDebrisPart.FJointHandle);

        // Apply the separation speed
        const vec3 SeparationVelocity = RootDebrisPart.FSeparationSpeed * SeparationDirection;
        ActivePartsSeparationVelocity += SeparationVelocity;

        ApplyImpulseToAllBodiesInGroup(Rigidbodies, newDebrisGroup.FDebrisParts, Invert(SeparationVelocity), true);
    }

    ApplyImpulseToAllActiveBodies(Rigidbodies, ActivePartsSeparationVelocity, true);

    FCurrentStagingGroupIndex++;

    return true;
}

template bool RocketManagerModule::Stage<ModuleAccessor<RigidbodyModule>, ModuleAccessor<NozzleEngineModule>>(const ModuleAccessor<RigidbodyModule>&,
      ModuleAccessor<NozzleEngineModule>&);

i32 RocketManagerModule::ActiveEnginePartIndex() const
{
    reverseforrange(i, 0, FActive.FParts.size())
    {
        if (FActive.FParts[i].FRole == ERocketPartRole::ENGINE)
        {
            return i;
        }
    }

    return -1;
}

i32 RocketManagerModule::NextDecouplerIndex() const
{
    reverseforrange(i, 0, FActive.FParts.size())
    {
        if (FActive.FParts[i].FbDecoupler)
        {
            return i;
        }
    }

    return -1;
}

void RocketManagerModule::SetRocketThrottle(const float Value)
{
    FRocketThrottle = Clamp01(Value);
}

void RocketManagerModule::SetSASActivated(const bool Value)
{
    FWasSASActivated = FSASActivated;
    FSASActivated = Value;
    if (FWasSASActivated && !FSASActivated)
    {
        ClearSASTarget();
    }
}

void RocketManagerModule::SetSASTarget(const quat& Target)
{
    FSASTarget = Target;
    FHasSASTarget = true;
}

void RocketManagerModule::VirtualInit(const EntityId& parUnitId, const ModuleParameters::ParameterContainer& parParameters)
{
    parent_type::VirtualInit(parUnitId, parParameters);

    vec3 Position = parParameters.Get_IFP<ModuleParameters::Position>(vec3{ });
    vec3 EulerAngles = parParameters.Get_IFP<ModuleParameters::EulerAnglesXYZ>(vec3{ });

    const RocketManagerModuleTemplate* moduleTemplate = Template<RocketManagerModuleTemplate>();

    // Create the rocket
    RocketRuntime::BuildRocketRuntime(FActive, moduleTemplate->Recipe(), Position, EulerAngles);

    // Create camera mover template
    ModuleParameters::ParameterContainer CamContainer = parParameters;
    CamContainer.Set<ModuleParameters::TargetId>(parUnitId);
    EntityFactory::RequestCreateEntity(moduleTemplate->GetRocketCameraMoverTemplate(), CamContainer);
}

/********************************************************************************************/
/********************************************************************************************/
/********************************************************************************************/

template<typename RigidbodyAccessor>
void RocketManagerModule::SetPositionAndVelocityForAllPartsUsingOffsets(const RigidbodyAccessor& Rigidbodies,
      const vec3& CoMPosition,
      const vec3& CoMVelocity,
      const MemoryView<const vec3>& parts) const
{
    AssertRelease(parts.size() == FActive.FParts.size());

    forrange(i, 0, FActive.FParts.size())
    {
        const EntityId& partId = FActive.FParts[i].FId;
        const RigidbodyModule* const rigidbody = Rigidbodies[partId];
        AssertRelease(rigidbody != nullptr);

        bool bSuccess = Physics::SetBodyPosition(rigidbody->BodyHandle(), CoMPosition + parts[i]);
        AssertRelease(bSuccess);

        bSuccess = Physics::SetBodyVelocity(rigidbody->BodyHandle(), CoMVelocity);
        AssertRelease(bSuccess);
    }
}

template void RocketManagerModule::SetPositionAndVelocityForAllPartsUsingOffsets<ModuleAccessor<RigidbodyModule>>(const ModuleAccessor<RigidbodyModule>&,
      const vec3&,
      const vec3&,
      const MemoryView<const vec3>&) const;

/********************************************************************************************/
/********************************************************************************************/
/********************************************************************************************/

template<typename RigidbodyAccessor>
void RocketManagerModule::ComputePartOffsetAndClearRotationVelocity(const RigidbodyAccessor& Rigidbodies, const vec3& CoMPosition, MemoryView<vec3>& parts) const
{
    AssertRelease(parts.size() == FActive.FParts.size());

    forrange(i, 0, FActive.FParts.size())
    {
        const EntityId& partId = FActive.FParts[i].FId;
        const RigidbodyModule* const rigidbody = Rigidbodies[partId];
        AssertRelease(rigidbody != nullptr);

        vec3 partPos;
        bool bSuccess = Physics::GetBodyPosition(rigidbody->BodyHandle(), partPos);
        AssertRelease(bSuccess);

        bSuccess = Physics::SetBodyRotationVelocity(rigidbody->BodyHandle(), vec3{ 0.f });
        AssertRelease(bSuccess);

        parts[i] = partPos - CoMPosition;
    }
}

template void RocketManagerModule::ComputePartOffsetAndClearRotationVelocity<ModuleAccessor<RigidbodyModule>>(const ModuleAccessor<RigidbodyModule>&,
      const vec3& CoMPosition,
      MemoryView<vec3>& parts) const;

/********************************************************************************************/
/********************************************************************************************/
/********************************************************************************************/

template<typename RigidbodyAccessor>
bool RocketManagerModule::ComputeActiveCenterOfMass(const RigidbodyAccessor& Rigidbodies, vec3& OutPosition, vec3* OutVelocity, float* OutMass) const
{
    return ComputeCenterOfMassInGroup(Rigidbodies, FActive, OutPosition, OutVelocity, OutMass);
}

template bool RocketManagerModule::ComputeActiveCenterOfMass<ModuleAccessor<RigidbodyModule>>(const ModuleAccessor<RigidbodyModule>&, vec3&, vec3*, float*) const;
template bool RocketManagerModule::ComputeActiveCenterOfMass<ManualLockModuleAccessor<RigidbodyModule>>(const ManualLockModuleAccessor<RigidbodyModule>&,
      vec3&,
      vec3*,
      float*) const;

template<typename RigidbodyAccessor>
bool RocketManagerModule::ComputeCenterOfMassInDebrisIndex(const RigidbodyAccessor& Rigidbodies, u32 DebrisIndex, vec3& OutPosition, vec3* OutVelocity, float* OutMass) const
{
    AssertRelease(DebrisIndex < FDebris.size());
    return ComputeCenterOfMassInGroup(Rigidbodies, FDebris[DebrisIndex].FDebrisParts, OutPosition, OutVelocity, OutMass);
}

template bool RocketManagerModule::ComputeCenterOfMassInDebrisIndex<ModuleAccessor<RigidbodyModule>>(const ModuleAccessor<RigidbodyModule>&, u32, vec3&, vec3*, float*) const;
template bool RocketManagerModule::ComputeCenterOfMassInDebrisIndex<ManualLockModuleAccessor<RigidbodyModule>>(const ManualLockModuleAccessor<RigidbodyModule>&,
      u32,
      vec3&,
      vec3*,
      float*) const;

template<typename RigidbodyAccessor>
bool RocketManagerModule::ComputeCenterOfMassInGroup(const RigidbodyAccessor& Rigidbodies, const RocketPartGroup& Group, vec3& OutPosition, vec3* OutVelocity, float* OutMass) const
{
    vec3 weightedPosition{ 0.f };
    vec3 weightedVelocity{ 0.f };
    float totalMass = 0.f;

    for (const RocketPart& part : Group.FParts)
    {
        const EntityId& partId = part.FId;
        const RigidbodyModule* const rigidbody = Rigidbodies[partId];
        if (rigidbody == nullptr)
        {
            return false;
        }

        const Physics::PhysicsBodyHandle& bodyHandle = rigidbody->BodyHandle();
        vec3 centerOfMass;
        float mass = 0.f;
        if (!Physics::GetBodyCenterOfMass(bodyHandle, centerOfMass) || !Physics::GetBodyMass(bodyHandle, mass))
        {
            return false;
        }

        weightedPosition = weightedPosition + centerOfMass * mass;
        totalMass += mass;

        if (OutVelocity != nullptr)
        {
            vec3 velocity;
            if (!Physics::GetBodyVelocity(bodyHandle, velocity))
            {
                return false;
            }
            weightedVelocity = weightedVelocity + velocity * mass;
        }
    }

    if (totalMass <= 0.f)
    {
        return false;
    }

    const float inverseTotalMass = 1.f / totalMass;
    OutPosition = weightedPosition * inverseTotalMass;
    if (OutVelocity != nullptr)
    {
        *OutVelocity = weightedVelocity * inverseTotalMass;
    }
    if (OutMass != nullptr)
    {
        *OutMass = totalMass;
    }
    return true;
}

template bool RocketManagerModule::ComputeCenterOfMassInGroup<ModuleAccessor<RigidbodyModule>>(const ModuleAccessor<RigidbodyModule>&,
      const RocketPartGroup&,
      vec3&,
      vec3*,
      float*) const;
template bool RocketManagerModule::ComputeCenterOfMassInGroup<ManualLockModuleAccessor<RigidbodyModule>>(const ManualLockModuleAccessor<RigidbodyModule>&,
      const RocketPartGroup&,
      vec3&,
      vec3*,
      float*) const;

/********************************************************************************************/
/********************************************************************************************/
/********************************************************************************************/

template<typename EngineAccessor>
bool RocketManagerModule::ComputeActiveThrust(const EngineAccessor& Engines, float& OutThrust) const
{
    OutThrust = 0.f;
    foreachitemconst(part, FActive.FParts)
    {
        if (part.FRole != ERocketPartRole::ENGINE)
            continue;

        const NozzleEngineModule* engine = Engines[part.FId];
        AssertRelease(engine != nullptr);
        if (engine->Throttle() > 0.f)
            OutThrust += engine->Throttle() * engine->MaxThrust();
    }
    return true;
}

template bool RocketManagerModule::ComputeActiveThrust<ModuleAccessor<NozzleEngineModule>>(const ModuleAccessor<NozzleEngineModule>&, float&) const;
template bool RocketManagerModule::ComputeActiveThrust<ManualLockModuleAccessor<NozzleEngineModule>>(const ManualLockModuleAccessor<NozzleEngineModule>&, float&) const;

/********************************************************************************************/
/********************************************************************************************/
/********************************************************************************************/

template<typename RigidbodyAccessor>
bool RocketManagerModule::ComputeActiveTotalMass(const RigidbodyAccessor& Rigidbodies, float& OutMass) const
{
    return ComputeTotalMassInGroup(Rigidbodies, FActive, OutMass);
}

template bool RocketManagerModule::ComputeActiveTotalMass<ModuleAccessor<RigidbodyModule>>(const ModuleAccessor<RigidbodyModule>&, float& OutMass) const;
template bool RocketManagerModule::ComputeActiveTotalMass<ManualLockModuleAccessor<RigidbodyModule>>(const ManualLockModuleAccessor<RigidbodyModule>&, float& OutMass) const;

template<typename RigidbodyAccessor>
bool RocketManagerModule::ComputeActiveDirectionalInertia(const RigidbodyAccessor& Rigidbodies, const vec3& Axis, float& OutInertia) const
{
    OutInertia = 0.f;
    if (LengthSq(Axis) < 1.e-8f)
        return false;

    vec3 stackCom;
    if (!ComputeActiveCenterOfMass(Rigidbodies, stackCom))
        return false;

    mat3 totalInertia;
    if (!ComputeActiveInertiaTensor(Rigidbodies, stackCom, totalInertia))
        return false;

    const vec3 axis = Normalize(Axis);
    OutInertia = Dot(axis, totalInertia * axis);
    return OutInertia > 1.e-4f;
}

template<typename RigidbodyAccessor>
bool RocketManagerModule::ComputeActiveInertiaTensor(const RigidbodyAccessor& Rigidbodies, const vec3& StackCom, mat3& OutInertia) const
{
    OutInertia = mat3();
    if (FActive.FParts.empty())
        return false;

    foreachitemconst(part, FActive.FParts)
    {
        const RigidbodyModule* rigidbody = Rigidbodies[part.FId];
        AssertRelease(rigidbody != nullptr);

        float mass = 0.f;
        vec3 bodyCom;
        mat3 bodyInertia;
        if (!Physics::GetBodyMass(rigidbody->BodyHandle(), mass) || !Physics::GetBodyCenterOfMass(rigidbody->BodyHandle(), bodyCom) ||
              !Physics::GetBodyInertiaWorld(rigidbody->BodyHandle(), bodyInertia))
            return false;

        const vec3 r = bodyCom - StackCom;
        const mat3 outer(r * r.x, r * r.y, r * r.z);
        mat3 shift = mat3::Identity() * Dot(r, r) - outer;
        shift *= mass;
        OutInertia = OutInertia + bodyInertia + shift;
    }

    return true;
}

template bool RocketManagerModule::ComputeActiveInertiaTensor<ModuleAccessor<RigidbodyModule>>(const ModuleAccessor<RigidbodyModule>&, const vec3&, mat3&) const;
template bool RocketManagerModule::ComputeActiveInertiaTensor<ManualLockModuleAccessor<RigidbodyModule>>(const ManualLockModuleAccessor<RigidbodyModule>&,
      const vec3&,
      mat3&) const;

template bool RocketManagerModule::ComputeActiveDirectionalInertia<ModuleAccessor<RigidbodyModule>>(const ModuleAccessor<RigidbodyModule>&, const vec3&, float&) const;
template bool RocketManagerModule::ComputeActiveDirectionalInertia<ManualLockModuleAccessor<RigidbodyModule>>(const ManualLockModuleAccessor<RigidbodyModule>&,
      const vec3&,
      float&) const;

template<typename RigidbodyAccessor>
bool RocketManagerModule::ComputeTotalMassInDebrisIndex(const RigidbodyAccessor& Rigidbodies, u32 DebrisIndex, float& OutMass) const
{
    AssertRelease(DebrisIndex < FDebris.size());
    return ComputeTotalMassInGroup(Rigidbodies, FDebris[DebrisIndex].FDebrisParts, OutMass);
}

template bool RocketManagerModule::ComputeTotalMassInDebrisIndex<ModuleAccessor<RigidbodyModule>>(const ModuleAccessor<RigidbodyModule>&, u32, float& OutMass) const;
template bool RocketManagerModule::ComputeTotalMassInDebrisIndex<ManualLockModuleAccessor<RigidbodyModule>>(const ManualLockModuleAccessor<RigidbodyModule>&,
      u32,
      float& OutMass) const;

template<typename RigidbodyAccessor>
bool RocketManagerModule::ComputeTotalMassInGroup(const RigidbodyAccessor& Rigidbodies, const RocketPartGroup& Group, float& OutMass) const
{
    OutMass = 0.f;
    foreachitemconst(part, Group.FParts)
    {
        const EntityId& partId = part.FId;
        const RigidbodyModule* const rigidbody = Rigidbodies[partId];
        AssertRelease(rigidbody != nullptr);

        float Mass = 0.f;
        if (!Physics::GetBodyMass(rigidbody->BodyHandle(), Mass))
        {
            return false;
        }
        OutMass += Mass;
    }
    return true;
}

template bool RocketManagerModule::ComputeTotalMassInGroup<ModuleAccessor<RigidbodyModule>>(const ModuleAccessor<RigidbodyModule>&, const RocketPartGroup&, float& OutMass) const;
template bool RocketManagerModule::ComputeTotalMassInGroup<ManualLockModuleAccessor<RigidbodyModule>>(const ManualLockModuleAccessor<RigidbodyModule>&,
      const RocketPartGroup&,
      float& OutMass) const;

/********************************************************************************************/
/********************************************************************************************/
/********************************************************************************************/
template<typename RigidbodyAccessor>
bool RocketManagerModule::ApplyForceToAllActiveBodies(const RigidbodyAccessor& Rigidbodies, const vec3& Force, const bool bTreatAsAcceleration) const
{
    return ApplyForceToAllBodiesInGroup(Rigidbodies, FActive, Force, bTreatAsAcceleration);
}

template bool RocketManagerModule::ApplyForceToAllActiveBodies<ModuleAccessor<RigidbodyModule>>(const ModuleAccessor<RigidbodyModule>&, const vec3&, const bool) const;

template<typename RigidbodyAccessor>
bool RocketManagerModule::ApplyForceToAllBodiesInDebrisIndex(const RigidbodyAccessor& Rigidbodies, u32 DebrisIndex, const vec3& Force, const bool bTreatAsAcceleration) const
{
    AssertRelease(DebrisIndex < FDebris.size());
    return ApplyForceToAllBodiesInGroup(Rigidbodies, FDebris[DebrisIndex].FDebrisParts, Force, bTreatAsAcceleration);
}

template bool RocketManagerModule::ApplyForceToAllBodiesInDebrisIndex<ModuleAccessor<RigidbodyModule>>(const ModuleAccessor<RigidbodyModule>&, u32, const vec3&, const bool) const;

template<typename RigidbodyAccessor>
bool RocketManagerModule::ApplyForceToAllBodiesInGroup(const RigidbodyAccessor& Rigidbodies, const RocketPartGroup& Group, const vec3& Force, const bool bTreatAsAcceleration) const
{
    for (const RocketPart& part : Group.FParts)
    {
        const EntityId& partId = part.FId;
        const RigidbodyModule* const rigidbody = Rigidbodies[partId];
        AssertRelease(rigidbody != nullptr);

        if (!Physics::AddForceToBody(rigidbody->BodyHandle(), Force, bTreatAsAcceleration))
        {
            return false;
        }
    }
    return true;
}

template bool RocketManagerModule::ApplyForceToAllBodiesInGroup<ModuleAccessor<RigidbodyModule>>(const ModuleAccessor<RigidbodyModule>&,
      const RocketPartGroup&,
      const vec3&,
      const bool) const;

/********************************************************************************************/
/********************************************************************************************/
/********************************************************************************************/

template<typename RigidbodyAccessor>
bool RocketManagerModule::ApplyImpulseToAllActiveBodies(const RigidbodyAccessor& Rigidbodies, const vec3& Impulse, const bool bTreatAsVelocityChange) const
{
    return ApplyImpulseToAllBodiesInGroup(Rigidbodies, FActive, Impulse, bTreatAsVelocityChange);
}

template bool RocketManagerModule::ApplyImpulseToAllActiveBodies<ModuleAccessor<RigidbodyModule>>(const ModuleAccessor<RigidbodyModule>&, const vec3&, const bool) const;

template<typename RigidbodyAccessor>
bool RocketManagerModule::ApplyImpulseToAllBodiesInDebrisIndex(const RigidbodyAccessor& Rigidbodies, u32 DebrisIndex, const vec3& Impulse, const bool bTreatAsVelocityChange) const
{
    AssertRelease(DebrisIndex < FDebris.size());
    return ApplyImpulseToAllBodiesInGroup(Rigidbodies, FDebris[DebrisIndex].FDebrisParts, Impulse, bTreatAsVelocityChange);
}

template bool RocketManagerModule::ApplyImpulseToAllBodiesInDebrisIndex<ModuleAccessor<RigidbodyModule>>(const ModuleAccessor<RigidbodyModule>&,
      u32,
      const vec3&,
      const bool) const;

template<typename RigidbodyAccessor>
bool RocketManagerModule::ApplyImpulseToAllBodiesInGroup(const RigidbodyAccessor& Rigidbodies,
      const RocketPartGroup& Group,
      const vec3& Impulse,
      const bool bTreatAsVelocityChange) const
{
    for (const RocketPart& part : Group.FParts)
    {
        const EntityId& partId = part.FId;
        const RigidbodyModule* const rigidbody = Rigidbodies[partId];
        AssertRelease(rigidbody != nullptr);

        if (!Physics::AddImpulseToBody(rigidbody->BodyHandle(), Impulse, bTreatAsVelocityChange))
        {
            return false;
        }
    }
    return true;
}

template bool RocketManagerModule::ApplyImpulseToAllBodiesInGroup<ModuleAccessor<RigidbodyModule>>(const ModuleAccessor<RigidbodyModule>&,
      const RocketPartGroup&,
      const vec3&,
      const bool) const;

} // namespace ECSEngine
