#include "stdafx.h"

#include "RocketPartRuntime.h"

#include "ECSCore/EntityFactory.h"
#include "ECSCore/ModuleParameters.h"

namespace ECSEngine
{

void RocketPart::RefreshCb()
{
    Cb = DELEGATE(&RocketPart::OnJointCreated, *this);
}

void RocketPart::OnJointCreated(const Physics::PhysicsJointHandle& Handle)
{
    FJointHandle = Handle;
}

namespace RocketRuntime
{

bool BuildRocketRuntime(RocketPartGroup& OutGroup, const RocketRecipe& Recipe, const vec3& Position, const vec3& EulerAngles)
{
    OutGroup.FParts.clear();
    OutGroup.FParts.reserve(Recipe.FRocketPartRecipes.size());

    std::vector<vec3> PartsPosition;
    PartsPosition.reserve(Recipe.FRocketPartRecipes.size());
    forrange(i, 0, Recipe.FRocketPartRecipes.size())
    {
        ModuleParameters::ParameterContainer parameters;
        parameters.Set<ModuleParameters::EulerAnglesXYZ>(EulerAngles);

        const RocketPartRecipe& partRecipe = Recipe.FRocketPartRecipes[i];
        i32 ParentIndex = partRecipe.FParentIndex;
        AssertRelease(ParentIndex < (i32)i);

        vec3 CurrentPosition;
        if (i == 0)
        {
            CurrentPosition = Position;
        }
        else if (partRecipe.FJointType != ERocketPartJoint::NONE)
        {
            const Physics::JointConfig* JointConfig = &partRecipe.FBallConfig.FCommon;
            if (partRecipe.FJointType == ERocketPartJoint::WELD)
            {
                JointConfig = &partRecipe.FWeldConfig.FCommon;
            }

            const mat4 R = EulerAnglesXYZ(EulerAngles.x, EulerAngles.y, EulerAngles.z); // rotation only
            CurrentPosition = PartsPosition[ParentIndex] + (R * vec4::MakeHomogeneousDirectionVec4(JointConfig->FAnchorALocal - JointConfig->FAnchorBLocal)).xyz();
        }
        else
        {
            AssertNotReachedMsg(std::format("The current part {} has no joint thus no position.", i).c_str());
        }
        PartsPosition.push_back(CurrentPosition);

        parameters.Set<ModuleParameters::Position>(CurrentPosition);

        RocketPart& part = OutGroup.FParts.emplace_back(RocketPart{ .FRecipeIndex = static_cast<i32>(i),
              .FJointType = partRecipe.FJointType,
              .FbDecoupler = partRecipe.FbDecoupler,
              .FSeparationSpeed = partRecipe.FSeparationSpeed,
              .FRole = partRecipe.FRole,
              .FFuelTankIndex = partRecipe.FFuelTankIndex });
        part.RefreshCb();

        if (part.FRole == ERocketPartRole::ENGINE)
        {
            parameters.Set<ModuleParameters::TargetId>(OutGroup.FParts[part.FFuelTankIndex].FId);
        }

        AssertRelease(partRecipe.FEntityTemplate != nullptr);
        part.FId = EntityFactory::RequestCreateEntity(partRecipe.FEntityTemplate, parameters);
        AssertRelease(part.FId.Valid());

        if (ParentIndex >= 0)
        {
            part.FParent = ParentIndex;

            const EntityId ParentId = OutGroup.FParts[ParentIndex].FId;
            switch (part.FJointType)
            {
            case ERocketPartJoint::BALL:
                PhysicsJointSpawner::Instance().AddBallJointToSpawn(ParentId, part.FId, partRecipe.FBallConfig, &part.Cb);
                break;
            case ERocketPartJoint::WELD:
                PhysicsJointSpawner::Instance().AddWeldJointToSpawn(ParentId, part.FId, partRecipe.FWeldConfig, &part.Cb);
                break;
            }
        }
    }

    return true;
}

} // namespace RocketRuntime

// namespace RocketRuntime
} // namespace ECSEngine