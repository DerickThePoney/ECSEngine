#pragma once
#include "Physics/JointsConfig.h"

namespace ECSEngine
{
class EntityTemplate;

enum class ERocketPartJoint : u8
{
    NONE,
    BALL,
    WELD
};

enum class ERocketPartRole : u8
{
    NONE,
    FUEL_TANK,
    ENGINE
};

struct RocketPartRecipe
{
    std::string FEntityTemplateName;
    const EntityTemplate* FEntityTemplate = nullptr;

    i32 FParentIndex = -1;

    ERocketPartJoint FJointType = ERocketPartJoint::NONE;
    Physics::BallJointConfig FBallConfig;
    Physics::WeldJointConfig FWeldConfig;

    bool FbDecoupler = false;
    float FSeparationSpeed = 2.f;

    ERocketPartRole FRole = ERocketPartRole::NONE;
    i32 FFuelTankIndex = -1;

    void FetchEntityTemplate();

    SERIALIZE()
    {
        PROPERTYFIELD(EntityTemplateName, "");
        PROPERTYFIELD(ParentIndex, -1);
        PROPERTYFIELD(JointType, ERocketPartJoint::NONE);
        PROPERTYFIELD(BallConfig, Physics::BallJointConfig{ });
        PROPERTYFIELD(WeldConfig, Physics::WeldJointConfig{ });
        PROPERTYFIELD(bDecoupler, false);
        PROPERTYFIELD(SeparationSpeed, 2.f);
        PROPERTYFIELD(Role, ERocketPartRole::NONE);
        PROPERTYFIELD(FuelTankIndex, -1);

        FetchEntityTemplate();
    }

    void DrawInEditor();
};

struct StagingGroup
{
    std::vector<u32> FEnginesToActivate;
    std::vector<u32> FPartsToDecouple;

    SERIALIZE()
    {
        PROPERTYFIELD(EnginesToActivate, std::vector<u32>());
        PROPERTYFIELD(PartsToDecouple, std::vector<u32>());
    }

    void DrawInEditor(const std::vector<RocketPartRecipe>& parts);
};

struct RocketRecipe
{
    std::vector<RocketPartRecipe> FRocketPartRecipes;

    std::vector<StagingGroup> FStagingGroups;

    void DrawInEditor();

    void FetchEntityTemplates();

    SERIALIZE()
    {
        PROPERTYFIELD(RocketPartRecipes, std::vector<RocketPartRecipe>());
        PROPERTYFIELD(StagingGroups, std::vector<StagingGroup>());
    }
};
} // namespace ECSEngine
