#include "stdafx.h"

#include "PlanetarySOIManager.h"

#include "ECSCore/ScopedModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "OrbitalPathFollowerModule.h"
#include "Physics/PhysicsAPI.h"
#include "PlanetGravityModule.h"
#include "PlanetaryBodySampledDataModule.h"
#include "RenderingCore/DrawCommands.h"
#include "RocketFlightSampledDataModule.h"
#include "RocketManagerModule.h"

namespace ECSEngine
{

void PlanetarySOIManager::RegisterPlanet(const EntityId& PlanetId, const EntityId& ParentPlanet)
{
    AssertRelease(FEntityToNodeIdx.find(PlanetId) == FEntityToNodeIdx.end());
    if (ParentPlanet.Valid())
    {
        auto itFind = FEntityToNodeIdx.find(ParentPlanet);
        AssertRelease(itFind != FEntityToNodeIdx.end());
        PlanetNode& ParentNode = FPlanetNodes[itFind->second];

        ParentNode.FPlanetChildren.push_back(PlanetId);
    }

    PlanetNode newNode;
    newNode.FParentPlanetId = ParentPlanet;
    newNode.FPlanetId = PlanetId;
    FPlanetNodes.push_back(newNode);
    FEntityToNodeIdx[PlanetId] = FPlanetNodes.size() - 1;
}

using InitializeAccessHelpers = ScopedModuleAccessor<MC<PlanetGravityModule, EEntityWorlds::STANDARD>, MC<OrbitalPathFollowerModule, EEntityWorlds::STANDARD>>;
void PlanetarySOIManager::Initialize()
{
    if (FPlanetNodes.empty())
        return;

    AssertRelease(!FPlanetNodes[0].FParentPlanetId.Valid());

    InitializeAccessHelpers accessHelpers;

    foreachitem(node, FPlanetNodes)
    {
        if (node.FbSOIInitialised)
            continue;

        if (node.FParentPlanetId.Valid())
        {
            const PlanetGravityModule* ParentPlanetGravityModule = accessHelpers.GetModule<PlanetGravityModule>(node.FParentPlanetId);
            const PlanetGravityModule* ThisPlanetGravityModule = accessHelpers.GetModule<PlanetGravityModule>(node.FPlanetId);
            const OrbitalPathFollowerModule* ThisPlanetOrbitFollowerModule = accessHelpers.GetModule<OrbitalPathFollowerModule>(node.FPlanetId);

            // RegisterPlanet runs from the scene action in this frame. The entities are created
            // by ProcessWithEntitiesCreation at the end of GameplayUpdate, so the first 1x
            // sphere-of-influence pass only has ids.
            if (ParentPlanetGravityModule == nullptr || ThisPlanetGravityModule == nullptr || ThisPlanetOrbitFollowerModule == nullptr)
                return;

            node.FSOIRadius = ThisPlanetOrbitFollowerModule->OrbitRadius() *
                  pow((ThisPlanetGravityModule->PlanetGravityConstant() / ParentPlanetGravityModule->PlanetGravityConstant()), 2.f / 5.f);
        }

        node.FbSOIInitialised = true;
    }

    FbInitialized = true;
}

using UpdateAccessHelpers = ScopedModuleAccessor<MC<PlanetGravityModule, EEntityWorlds::STANDARD>,
      MC<RigidbodyModule, EEntityWorlds::STANDARD>,
      MC<PlanetaryBodySampledDataModule, EEntityWorlds::STANDARD>,
      MC<RocketManagerModule, EEntityWorlds::STANDARD>,
      MC<RocketFlightSampledDataModule, EEntityWorlds::STANDARD>>;

bool PlanetarySOIManager::Update()
{
    if (!FbInitialized)
    {
        Initialize();
        if (!FbInitialized)
            return false;
    }

    UpdateAccessHelpers accessHelpers;

    bool bChanged = false;
    foreachitem(rocketManager, accessHelpers.Accessor<RocketManagerModule>())
    {
        const RocketFlightSampledDataModule* sample = accessHelpers.GetModule<RocketFlightSampledDataModule>(rocketManager.UnitId());
        AssertRelease(sample != nullptr);
        vec3 RocketPosition;
        if (sample->Current().FVessel.FbValid)
            RocketPosition = sample->Current().FVessel.FPosition;
        else if (!rocketManager.ComputeActiveCenterOfMass(accessHelpers.Accessor<RigidbodyModule>(), RocketPosition))
            continue;

        EntityId RocketGravity = rocketManager.CurrentGravityTarget();
        if (!RocketGravity.Valid())
        {
            RocketGravity = FPlanetNodes[0].FPlanetId;
        }

        bool bShouldContinueSearching = true;

        std::queue<EntityId> targetsToSearch;
        targetsToSearch.push(RocketGravity);
        while (!targetsToSearch.empty())
        {
            EntityId CurrentTarget = targetsToSearch.front();
            targetsToSearch.pop();

            AssertRelease(FEntityToNodeIdx.find(CurrentTarget) != FEntityToNodeIdx.end());
            const PlanetNode& targetNode = FPlanetNodes[FEntityToNodeIdx[CurrentTarget]];

            if (targetNode.FParentPlanetId.Valid())
            {
                // Finite SOI, need to check that we're still in
                const PlanetaryBodySampledDataModule* targetSample = accessHelpers.GetModule<PlanetaryBodySampledDataModule>(CurrentTarget);
                AssertRelease(targetSample != nullptr);

                vec3 TargetPosition;
                if (targetSample->Sample().FbValid)
                {
                    TargetPosition = targetSample->Sample().FPosition;
                }
                else
                {
                    RigidbodyModule* targetBody = accessHelpers.GetModule<RigidbodyModule>(CurrentTarget);
                    AssertRelease(targetBody != nullptr);
                    Physics::GetBodyCenterOfMass(targetBody->BodyHandle(), TargetPosition);
                }

                const float DistanceToTargetSq = LengthSq(RocketPosition - TargetPosition);

                const float stayingInRadius = 1.02f * targetNode.FSOIRadius;
                if (DistanceToTargetSq > stayingInRadius * stayingInRadius)
                {
                    RocketGravity = targetNode.FParentPlanetId;
                    break;
                }

                if (DistanceToTargetSq <= targetNode.FSOIRadius * targetNode.FSOIRadius)
                {
                    RocketGravity = CurrentTarget;
                }
            }

            foreachitem(childPlanet, targetNode.FPlanetChildren)
            {
                targetsToSearch.push(childPlanet);
            }
        }
        bChanged = bChanged || rocketManager.CurrentGravityTarget() != RocketGravity;
        rocketManager.SetCurrentGravityTarget(RocketGravity);
    }

    return bChanged;
}

const PlanetNode* PlanetarySOIManager::FindNode(const EntityId& planetId) const
{
    if (!FbInitialized)
        return nullptr;

    const auto it = FEntityToNodeIdx.find(planetId);
    if (it == FEntityToNodeIdx.end())
        return nullptr;

    return &FPlanetNodes[it->second];
}

void PlanetarySOIManager::DrawDebug(Rendering::DrawCommandBuffer* buffer, const Rendering::MaterialInstanceHandle& material)
{
    if (!FbInitialized)
        return;

    using DrawAccessHelpers = ScopedModuleAccessor<MC<RigidbodyModule, EEntityWorlds::STANDARD>, MC<PlanetaryBodySampledDataModule, EEntityWorlds::STANDARD>>;
    DrawAccessHelpers accessHelpers;

    foreachitem(node, FPlanetNodes)
    {
        if (node.FSOIRadius <= 0.f)
            continue;

        vec3 centerOfMass;
        const PlanetaryBodySampledDataModule* bodySample = accessHelpers.GetModule<PlanetaryBodySampledDataModule>(node.FPlanetId);
        if (bodySample != nullptr && bodySample->Sample().FbValid)
        {
            centerOfMass = bodySample->Sample().FPosition;
        }
        else
        {
            const RigidbodyModule* body = accessHelpers.GetModule<RigidbodyModule>(node.FPlanetId);
            if (body == nullptr || !Physics::GetBodyCenterOfMass(body->BodyHandle(), centerOfMass))
                continue;
        }

        buffer->DrawDebugSphere(material, centerOfMass, node.FSOIRadius, 0xFFFF8800u);
    }
}

} // namespace ECSEngine