#include "stdafx.h"

#include "RocketUIController.h"

#include "Common/CameraManager.h"
#include "Common/Profiling.h"
#include "ECSCore/AdjustableDebugParameters.h"
#include "ECSCore/ScopedModuleAccessor.h"
#include "ECSCore/WorldIds.h"
#include "ECSGameplay_Common/PhysicsFloatingOriginModule.h"
#include "ECSGameplay_Common/RigidbodyModule.h"
#include "FuelTankModule.h"
#include "NozzleEngineModule.h"
#include "OrbitalPathFollowerModule.h"
#include "Physics/PhysicsAPI.h"
#include "Physics/PhysicsEngineConfiguration.h"
#include "PlanetAtmosphereModule.h"
#include "PlanetGravityModule.h"
#include "PlanetaryBodySampledDataModule.h"
#include "PlayerControlledRocketModule.h"
#include "RenderingCore/DrawCommands.h"
#include "RocketCameraMoverModule.h"
#include "RocketFlightSampledDataModule.h"
#include "RocketManagerModule.h"
#include "TimeWarpManager.h"

namespace ECSEngine
{
namespace UI
{
using AccessHelpers = ScopedModuleAccessor<MC<RocketManagerModule, EEntityWorlds::STANDARD>,
      MC<PlayerControlledRocketModule, EEntityWorlds::STANDARD>,
      MC<RocketFlightSampledDataModule, EEntityWorlds::STANDARD>,
      MC<RigidbodyModule, EEntityWorlds::STANDARD>,
      MC<PlanetGravityModule, EEntityWorlds::STANDARD>,
      MC<PlanetaryBodySampledDataModule, EEntityWorlds::STANDARD>,
      MC<PlanetAtmosphereModule, EEntityWorlds::STANDARD>,
      MC<FuelTankModule, EEntityWorlds::STANDARD>,
      MC<NozzleEngineModule, EEntityWorlds::STANDARD>,
      MC<PhysicsFloatingOriginModule, EEntityWorlds::STANDARD>,
      MC<OrbitalPathFollowerModule, EEntityWorlds::STANDARD>,
      MC<RocketCameraMoverModule, EEntityWorlds::CAMERA>>;

struct ActiveBurnReadout
{
    float FThrust = 0.f;
    float FFuelFlow = 0.f;
    float FRemainingFuel = 0.f;
    float FMaxFuel = 0.f;
};

constexpr float kStandardGravity = 9.80665f;

ActiveBurnReadout ReadActiveBurn(AccessHelpers& helpers, const std::vector<EntityId>& engines)
{
    ActiveBurnReadout out;
    std::vector<EntityId> countedTanks;
    foreachitemconst(engineId, engines)
    {
        if (!engineId.Valid())
            continue;

        const NozzleEngineModule* engine = helpers.GetModule<NozzleEngineModule>(engineId);
        if (engine == nullptr || !engine->IsActivated())
            continue;

        const EntityId& tankId = engine->AssociatedFuelTank();
        if (!tankId.Valid())
            continue;

        const FuelTankModule* fuelTank = helpers.GetModule<FuelTankModule>(tankId);
        if (fuelTank == nullptr)
            continue;

        bool bCounted = false;
        foreachitemconst(counted, countedTanks)
        {
            if (counted == tankId)
            {
                bCounted = true;
                break;
            }
        }
        if (!bCounted)
        {
            countedTanks.push_back(tankId);
            out.FRemainingFuel += fuelTank->CurrentRemainingFuelMass();
            out.FMaxFuel += fuelTank->GetMaxFuelMass();
        }

        if (fuelTank->IsTankEmpty())
            continue;

        out.FThrust += engine->MaxThrust();
        const float isp = engine->ISP();
        if (isp > 1.e-4f)
            out.FFuelFlow += engine->MaxThrust() / (isp * kStandardGravity);
    }
    return out;
}

void RocketUIController::VirtualUpdate()
{
    SCOPED_PROFILE_CLASS(RocketUIController, VirtualUpdate);

    UIController::VirtualUpdate();

    AccessHelpers accessHelpers;

    AssertRelease(accessHelpers.Accessor<PlayerControlledRocketModule>().size() <= 1);
    PlayerControlledRocketModule* controlledPlayer = nullptr;
    if (accessHelpers.Accessor<PlayerControlledRocketModule>().size() == 1)
        controlledPlayer = &accessHelpers.Accessor<PlayerControlledRocketModule>().begin().GetRef();

    ImGui::Begin("Rocket UI", (bool*)0, ImGuiWindowFlags_AlwaysAutoResize);

    FHasSASTargetDraw = false;
    u32 rocketIndex = 0;
    foreachitem(rocketManager, accessHelpers.Accessor<RocketManagerModule>())
    {
        ImGui::SeparatorText(std::format("Rocket {}", rocketIndex++).c_str());
        ImGui::Indent();

        if (!rocketManager.CurrentGravityTarget().Valid())
        {
            ImGui::Unindent();
            continue;
        }

        const RocketFlightSampledDataModule* sample = accessHelpers.GetModule<RocketFlightSampledDataModule>(rocketManager.UnitId());
        AssertRelease(sample != nullptr);
        const RocketFlightPhaseSample& phase = sample->PostPhysics();
        if (!phase.FVessel.FbValid || !phase.FbParentPoseValid)
        {
            ImGui::Unindent();
            continue;
        }

        const PlanetGravityModule* planetModule = accessHelpers.GetModule<PlanetGravityModule>(phase.FParentId);
        AssertRelease(planetModule != nullptr);

        const vec3 RelativeVelocity = phase.FVessel.FVelocity - phase.FParentVelocity;
        const vec3 PlanetToRocket = phase.FVessel.FPosition - phase.FParentPosition;
        const float LPlanetToRocket = Length(PlanetToRocket);
        const vec3 UpDirection = Normalize(PlanetToRocket);
        const float Altitude = phase.FAltitude;
        const float VerticalSpeed = Dot(RelativeVelocity, UpDirection);
        const float HorizontalSpeed = Length(RelativeVelocity - VerticalSpeed * UpDirection);
        const vec3 RocketPosition = phase.FVessel.FPosition;
        const vec3 PlanetPosition = phase.FParentPosition;

        ImGui::SeparatorText("Altitude and speed data");
        ImGui::Text("Altitude : %.3f m", Altitude);
        ImGui::Text("Vertical speed : %.3f m/s", VerticalSpeed);
        ImGui::Text("Horizontal speed : %.3f m/s", HorizontalSpeed);
        ImGui::Text("Warp : %ux", TimeWarpManager::Instance().CurrentTimeWarpMultiplier());

        if (phase.FDensity > 0.f)
        {
            ImGui::Text("In atmosphere");
            ImGui::Text("Air density : %.5f kg/m3", phase.FDensity);
            ImGui::Text("Dynamic pressure : %.3f Pa", phase.FDynamicPressure);
        }
        else
        {
            ImGui::Text("In space");
        }

        float energy = 0.f;
        float eccentricity = 0.f;
        float periapsisAltitude = 0.f;
        float apoapsisAltitude = -1.f;
        if (phase.FOrbit.FbActive)
        {
            energy = (float)phase.FOrbit.FOrbitalEnergy;
            eccentricity = (float)phase.FOrbit.FEccentricity;
            periapsisAltitude = (float)(phase.FOrbit.FSemiMajor * (1.0 - phase.FOrbit.FEccentricity)) - planetModule->PlanetRadius();
            if (phase.FOrbit.FOrbitalEnergy < 0.0)
                apoapsisAltitude = (float)(phase.FOrbit.FSemiMajor * (1.0 + phase.FOrbit.FEccentricity)) - planetModule->PlanetRadius();
        }
        else
        {
            const float rocketSpeedSq = LengthSq(RelativeVelocity);
            const float mu = planetModule->PlanetGravityConstant();
            energy = 0.5f * rocketSpeedSq - mu / LPlanetToRocket;
            const vec3 h = Cross(PlanetToRocket, RelativeVelocity);
            const float hSq = Dot(h, h);
            eccentricity = sqrtf(1.f + 2.f * energy * hSq / (mu * mu));
            const float semiMajor = -mu / (2.f * energy);
            periapsisAltitude = semiMajor * (1.f - eccentricity) - planetModule->PlanetRadius();
            if (energy < 0.f)
                apoapsisAltitude = semiMajor * (1.f + eccentricity) - planetModule->PlanetRadius();
        }

        ImGui::SeparatorText("Trajectory data");
        ImGui::Text("Energy : %.3f", energy);
        ImGui::Text("Eccentricity : %.3f", eccentricity);
        ImGui::Text("Periapsis : %.3f", periapsisAltitude);
        ImGui::Text("Apoapsis : %.3f", (energy < 0) ? apoapsisAltitude : -1.f);

        const bool bControlled = controlledPlayer != nullptr && controlledPlayer->ControlledRocket() == rocketManager.UnitId();
        const ActiveBurnReadout burn = ReadActiveBurn(accessHelpers, phase.FActiveEngines);

        if (bControlled)
        {
            ImGui::SeparatorText("Maneuver node");
            ManeuverNode& node = controlledPlayer->GetManeuverNode();
            if (!node.Active())
            {
                ImGui::Text("No maneuver node");
            }
            else
            {
                ImGui::Text("Time to node : %.3f s", node.TimeToNode());
                if (node.TimeToBurn() < 0.0)
                    ImGui::Text("Time to burn : burn now");
                else
                    ImGui::Text("Time to burn : %.3f s", node.TimeToBurn());

                const float burnThrust = burn.FThrust;
                const float burnMass = phase.FVessel.FMass;
                const float deltaV = Length(node.BurnCommand());
                const float burnDuration = (burnMass > 0.f && burnThrust > 1.e-4f) ? deltaV * burnMass / burnThrust : 0.f;
                ImGui::Text("Burn duration : %.3f s", burnDuration);

                vec3 burnCommand = node.BurnCommand();
                if (ImGui::DragFloat3("Prograde, normal, radial", &burnCommand.x, 1.f, 0.f, 0.f, "%.1f m/s"))
                {
                    node.SetBurnCommand(burnCommand);
                    const double duration = (burnMass > 0.f && burnThrust > 1.e-4f) ? (double)Length(burnCommand) * (double)burnMass / (double)burnThrust : 0.0;
                    node.SetTimeToBurn(node.TimeToNode() - 0.5 * duration);
                }

                if (ImGui::Button("Clear node"))
                {
                    node.SetActive(false);
                    node.SetBurnCommand(vec3(0.f));
                    node.SetTimeToNode(0.0);
                    node.SetTimeToBurn(0.0);
                }
            }
        }

        FHasTransferBurn = false;

        ImGui::SeparatorText("Engine data");
        ImGui::Text("Engine activated : %d", rocketManager.EngineFiring());
        if (bControlled)
        {
            float CurrentThrottle = controlledPlayer->RocketThrottle();
            ImGui::SliderFloat("Rocket throttle", &CurrentThrottle, 0.f, 1.f);
            controlledPlayer->SetRocketThrottle(CurrentThrottle);
        }

        const float fuelFraction = (burn.FMaxFuel > 1.e-4f) ? burn.FRemainingFuel / burn.FMaxFuel : 0.f;
        ImGui::ProgressBar(fuelFraction, vec2(-1.f, 0.f), std::format("Remaining fuel mass {}", burn.FRemainingFuel).c_str());

        const float Mass = phase.FVessel.FMass;

        float Thrust = 0.f;
        if (burn.FRemainingFuel > 0.f)
            rocketManager.ComputeActiveThrust(accessHelpers.Accessor<NozzleEngineModule>(), Thrust);
        const float Weight = Mass * Length(rocketManager.LastTurnGravity());
        const float TWR = (Weight > 1e-4f) ? Thrust / Weight : 0.f;

        float RemainingDV = 0.f;
        const float dryMass = Mass - burn.FRemainingFuel;
        if (burn.FFuelFlow > 1.e-6f && dryMass > 1.e-4f && Mass > dryMass)
        {
            const float exhaustSpeed = burn.FThrust / burn.FFuelFlow;
            RemainingDV = exhaustSpeed * log(Mass / dryMass);
        }
        ImGui::Text("Thrust to weight ratio: %.3f", TWR);
        ImGui::Text("Remaining DV: %.3f", RemainingDV);

        if (bControlled)
        {
            ImGui::SeparatorText("SAS data");
            bool bSASActivated = controlledPlayer->SASActivated();
            ImGui::Checkbox("SAS Activated", &bSASActivated);
            controlledPlayer->SetSASActivated(bSASActivated);

            int SASMode = (int)controlledPlayer->SASMode();
            ImGui::RadioButton("Stability", &SASMode, (int)ESASMode::STABILITY);
            ImGui::SameLine();
            ImGui::RadioButton("Target", &SASMode, (int)ESASMode::MANEUVER_TARGET);
            ImGui::SameLine();
            ImGui::RadioButton("Prograde", &SASMode, (int)ESASMode::PROGRADE);
            ImGui::SameLine();
            ImGui::RadioButton("Retrograde", &SASMode, (int)ESASMode::RETROGRADE);
            ImGui::RadioButton("Radial out", &SASMode, (int)ESASMode::RADIALOUT);
            ImGui::SameLine();
            ImGui::RadioButton("Radial in", &SASMode, (int)ESASMode::RADIALIN);
            ImGui::SameLine();
            ImGui::RadioButton("Normal", &SASMode, (int)ESASMode::NORMAL);
            ImGui::SameLine();
            ImGui::RadioButton("Anti-normal", &SASMode, (int)ESASMode::ANTINORMAL);

            controlledPlayer->SetSASMode((ESASMode)SASMode);

            ImGui::Checkbox("Draw SAS Target", &FDrawSASTarget);
            if (bSASActivated && FDrawSASTarget && controlledPlayer->HasSASTarget())
            {
                const vec3 nose = (mat4(controlledPlayer->SASTarget()) * vec4(0.f, 1.f, 0.f, 0.f)).xyz();
                FSASTargetOrigin = RocketPosition;
                FSASTargetDirection = Normalize(nose);
                FHasSASTargetDraw = true;
            }
        }

        const float transferRadius = LPlanetToRocket;
        if (transferRadius > planetModule->PlanetRadius())
        {
            foreachitem(follower, accessHelpers.Accessor<OrbitalPathFollowerModule>())
            {
                if (follower.ParentObject() != rocketManager.CurrentGravityTarget())
                    continue;

                const float moonOrbitRadius = follower.OrbitRadius();
                if (transferRadius >= moonOrbitRadius)
                    continue;

                vec3 moonPosition;
                const PlanetaryBodySampledDataModule* moonSample = accessHelpers.GetModule<PlanetaryBodySampledDataModule>(follower.UnitId());
                if (moonSample != nullptr && moonSample->Sample().FbValid)
                {
                    moonPosition = moonSample->Sample().FPosition;
                }
                else
                {
                    const RigidbodyModule* moonBody = accessHelpers.GetModule<RigidbodyModule>(follower.UnitId());
                    if (moonBody == nullptr || !Physics::GetBodyCenterOfMass(moonBody->BodyHandle(), moonPosition))
                        continue;
                }

                vec3 moonOffset = moonPosition - PlanetPosition;
                moonOffset.y = 0.f;
                if (LengthSq(moonOffset) < 1.f)
                    continue;

                const vec3 moonDir = Normalize(moonOffset);
                const float phase = Pi() * (1.f - powf((transferRadius + moonOrbitRadius) / (2.f * moonOrbitRadius), 1.5f));
                const float c = Cos(phase);
                const float s = Sin(phase);
                const vec3 burnDir(moonDir.x * c + moonDir.z * s, 0.f, moonDir.z * c - moonDir.x * s);
                FTransferBurn = PlanetPosition + Normalize(burnDir) * transferRadius;
                FHasTransferBurn = true;
                break;
            }
        }

        PhysicsFloatingOriginModule* origin = bControlled ? accessHelpers.GetModule<PhysicsFloatingOriginModule>(controlledPlayer->UnitId()) : nullptr;
        if (origin != nullptr)
        {
            ImGui::SeparatorText("Floating origin");
            ImGui::Text("Origin shift enabled : %s", Physics::GetConfig().FbEnableOriginShift ? "yes" : "no");

            const dvec3& absoluteOrigin = origin->Origin();
            ImGui::Text("Origin : %.3f %.3f %.3f", absoluteOrigin.x, absoluteOrigin.y, absoluteOrigin.z);
            ImGui::Text("Local vessel COM : %.3f %.3f %.3f", RocketPosition.x, RocketPosition.y, RocketPosition.z);
            ImGui::Text("Distance to local zero : %.3f m", Length(RocketPosition));

            float bubbleRadius = static_cast<float>(origin->BubbleRadius());
            if (ImGui::SliderFloat("Bubble radius", &bubbleRadius, 50.f, 20000.f, "%.0f m"))
                origin->SetBubbleRadius(bubbleRadius);
            FOriginBubbleRadius = bubbleRadius;

            ImGui::Text("Planet local COM : %.3f %.3f %.3f", PlanetPosition.x, PlanetPosition.y, PlanetPosition.z);

            foreachitem(mover, accessHelpers.Accessor<RocketCameraMoverModule>())
            {
                if (mover.TargetedRocket() != rocketManager.UnitId())
                    continue;

                ImGui::Text("Camera distance : %.3f m", mover.Distance());
                const Camera* camera = CameraManager::Instance().GetCamera(mover.CamId());
                if (camera != nullptr)
                {
                    ImGui::Text("Near plane : %.4f", camera->Near());
                    ImGui::Text("Far plane : %.1f", camera->Far());
                }
            }
        }
        ImGui::Unindent();
    }

    ImGui::End();
}

void RocketUIController::DrawDebug(Rendering::DrawCommandBuffer* buffer, const Rendering::MaterialInstanceHandle& material) const
{
    if (FHasTransferBurn)
        buffer->DrawDebugSphere(material, FTransferBurn, 150.f, 0xFF44FF88u);

    if (FHasSASTargetDraw)
        buffer->DrawDebugArrow(material, FSASTargetOrigin, FSASTargetDirection, 20.f, 0xFF00FFFFu);

    ADJUSTABLE_DEBUG_PARAMETER_BOOLEAN(drawOriginBubble, false, "Draw floating point origin", "Physics/Floating Point Origin");
    if (drawOriginBubble)
    {
        constexpr float originMarkerRadius = 5.f;
        buffer->DrawDebugSphere(material, vec3(0.f), FOriginBubbleRadius, 0xFF00FFFFu);
        buffer->DrawDebugSphere(material, vec3(0.f), originMarkerRadius, 0xFFFFFFFFu);
    }
}
} // namespace UI
} // namespace ECSEngine
