#include "stdafx.h"

#include "KeplerWarpCaptureSystem.h"

#include "ECSCore/ModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "KeplerWarpModule.h"
#include "Physics/PhysicsAPI.h"
#include "PlanetaryBodySampledDataModule.h"
#include "PlanetGravityModule.h"
#include "PlayerControlledRocketModule.h"
#include "RocketManagerModule.h"
#include "TimeWarpManager.h"

namespace ECSEngine
{

KeplerWarpCaptureSystem::KeplerWarpCaptureSystem()
{
    RegisterDependency<RocketManagerModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlayerControlledRocketModule>(EEntityWorlds::STANDARD);
    RegisterDependency<RigidbodyModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetaryBodySampledDataModule>(EEntityWorlds::STANDARD);
    RegisterDependency<KeplerWarpModule>(EEntityWorlds::STANDARD);
    RegisterDependency<PlanetGravityModule>(EEntityWorlds::STANDARD);
}

void KeplerWarpCaptureSystem::VirtualUpdate()
{
    ModuleSystem::VirtualUpdate();

    const u32 CurrentTimeWarpMult = TimeWarpManager::Instance().CurrentTimeWarpMultiplier();
    bool bJustEntered = false;
    bool bJustExited = false;

    if (CurrentTimeWarpMult == 1 && PreviousMultiplier > 1)
    {
        bJustExited = true;
    }
    else if (PreviousMultiplier == 1 && CurrentTimeWarpMult > 1)
    {
        bJustEntered = true;
    }
    PreviousMultiplier = CurrentTimeWarpMult;

    if (CurrentTimeWarpMult == 1 && !bJustExited)
        return;

    ModuleAccessor<RocketManagerModule> rocketAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<PlayerControlledRocketModule> playerAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<KeplerWarpModule> keplerWarpAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<RigidbodyModule> rigidbodyAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetaryBodySampledDataModule> bodySampleAccessor(EEntityWorlds::STANDARD);
    ModuleAccessor<PlanetGravityModule> planetGravityAccessor(EEntityWorlds::STANDARD);

    AssertRelease(playerAccessor.size() <= 1);
    const EntityId controlledRocketId = (playerAccessor.size() == 1) ? (*playerAccessor.begin()).ControlledRocket() : EntityId();

    foreachitem(rocket, rocketAccessor)
    {
        KeplerWarpModule* keplerModule = keplerWarpAccessor[rocket.UnitId()];
        AssertRelease(keplerModule != nullptr);

        KeplerPropagatorState& RocketState = keplerModule->KeplerState();

        if (bJustExited)
        {
            RocketState.FbActive = false;
            keplerModule->SetCapturedParent(EntityId());
            continue;
        }

        const EntityId& PlanetId = rocket.CurrentGravityTarget();
        if (!PlanetId.Valid())
            continue;

        const bool bParentChanged = RocketState.FbActive && keplerModule->CapturedParent() != PlanetId;
        if (!bJustEntered && RocketState.FbActive && !bParentChanged)
            continue;

        const PlanetGravityModule* const planetGravity = planetGravityAccessor[PlanetId];
        AssertRelease(planetGravity != nullptr);

        const PlanetaryBodySampledDataModule* planetSample = bodySampleAccessor[PlanetId];
        AssertRelease(planetSample != nullptr);

        vec3 comPlanetPos, comPlanetVel;
        if (planetSample->Sample().FbValid)
        {
            comPlanetPos = planetSample->Sample().FPosition;
            comPlanetVel = planetSample->Sample().FVelocity;
        }
        else
        {
            const RigidbodyModule* const planetBody = rigidbodyAccessor[PlanetId];
            AssertRelease(planetBody != nullptr);
            if (!Physics::GetBodyCenterOfMass(planetBody->BodyHandle(), comPlanetPos))
                continue;
            if (!Physics::GetBodyVelocity(planetBody->BodyHandle(), comPlanetVel))
                continue;
        }

        const dvec3 comPlanetPosD(comPlanetPos.x, comPlanetPos.y, comPlanetPos.z);
        const dvec3 comPlanetVelD(comPlanetVel.x, comPlanetVel.y, comPlanetVel.z);

        vec3 comPos, comVel;
        if (!rocket.ComputeActiveCenterOfMass(rigidbodyAccessor, comPos, &comVel))
            continue;

        keplerModule->SetPartsSize(rocket.ActivePartsSize());
        auto parts = keplerModule->PartsOffset();
        rocket.ComputePartOffsetAndClearRotationVelocity(rigidbodyAccessor, comPos, parts);

        const dvec3 comPosD(comPos.x, comPos.y, comPos.z);
        const dvec3 comVelD(comVel.x, comVel.y, comVel.z);
        keplerModule->SetPosition(comPosD);
        keplerModule->SetVelocity(comVelD);

        const bool bCaptured = KeplerPropagator::TryCapture(RocketState, comPlanetPosD, comPlanetVelD, comPosD, comVelD, planetGravity->PlanetGravityConstant());

        if (!bCaptured)
        {
            keplerModule->SetCapturedParent(EntityId());
            if (rocket.UnitId() == controlledRocketId)
                TimeWarpManager::Instance().SetTimeWarpIndex(0);
        }
        else
        {
            keplerModule->SetCapturedParent(PlanetId);
        }
    }
}

} // namespace ECSEngine
