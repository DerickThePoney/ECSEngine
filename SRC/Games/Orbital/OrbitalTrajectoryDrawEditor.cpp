#include "stdafx.h"

#include "OrbitalTrajectoryDrawEditor.h"

#include "PlanetOrbitDrawConfig.h"
#include "RocketTrajectoryDrawConfig.h"
#include "RenderingCore/GLFWDisplayWindowHandler.h"

namespace ECSEngine
{
namespace ImGUITools
{
namespace
{
constexpr ImGuiColorEditFlags ColorFlags = ImGuiColorEditFlags_Float | ImGuiColorEditFlags_AlphaBar;

bool EditColor(const char* label, vec4& color)
{
    return ImGui::ColorEdit4(label, &color.x, ColorFlags);
}

bool EditSampleCount(const char* label, u32& sampleCount)
{
    int value = (int)sampleCount;
    if (!ImGui::InputInt(label, &value))
        return false;

    sampleCount = (value < 0) ? 0u : (u32)value;
    return true;
}

void DrawPlanetOrbitTab()
{
    PlanetOrbitDrawConfig& config = PlanetOrbitDrawConfig::Instance();
    bool changed = false;

    ImGui::SeparatorText("Color");
    changed |= EditColor("Ring color", config.FRingColor);

    ImGui::SeparatorText("Sampling");
    changed |= EditSampleCount("Sample count", config.FSampleCount);

    if (changed)
        config.ClampValues();
}

void DrawRocketTrajectoryTab()
{
    RocketTrajectoryDrawConfig& config = RocketTrajectoryDrawConfig::Instance();
    bool changed = false;

    ImGui::SeparatorText("Colors");
    changed |= EditColor("Leg 1", config.FLegColor0);
    changed |= EditColor("Leg 2", config.FLegColor1);
    changed |= EditColor("Leg 3", config.FLegColor2);
    changed |= EditColor("Leg 4", config.FLegColor3);
    changed |= EditColor("Post-burn", config.FPostBurnColor);
    changed |= EditColor("Burn direction", config.FBurnVectorColor);
    changed |= EditColor("Periapsis", config.FPeriapsisColor);
    changed |= EditColor("Apoapsis", config.FApoapsisColor);
    changed |= EditColor("Node circle", config.FNodeCircleColor);
    changed |= EditColor("Burn start circle", config.FBurnStartCircleColor);

    ImGui::SeparatorText("Sampling");
    changed |= EditSampleCount("Samples per leg", config.FSampleCount);
    changed |= ImGui::InputFloat("Hyperbola time cap (s)", &config.FHyperbolaTimeCap);

    ImGui::SeparatorText("Markers");
    changed |= ImGui::InputFloat("Burn direction scale (m per m/s)", &config.FBurnVectorScale);
    changed |= ImGui::InputFloat("Periapsis and apoapsis size (m)", &config.FMarkerSize);
    changed |= ImGui::InputFloat("Node circle radius (camera fraction)", &config.FNodeCircleRadiusFraction, 0.f, 0.f, "%.4f");
    changed |= ImGui::InputFloat("Burn start radius (camera fraction)", &config.FBurnStartCircleRadiusFraction, 0.f, 0.f, "%.4f");

    if (changed)
        config.ClampValues();
}
} // namespace

class TrajectoryDrawEditor
{
public:
    void DrawEditor(bool* parOpen, float parMenuBarHeight);

private:
    void DrawMenuBar();
};

void TrajectoryDrawEditor::DrawEditor(bool* parOpen, float parMenuBarHeight)
{
    const uvec2 uwindowSize = Rendering::GLFWDisplayWindowHandler::Instance().GetSize();
    const vec2 windowSize(uwindowSize.x, uwindowSize.y);
    ImGui::SetNextWindowSize(windowSize * vec2(1.0f, 1.0f - (parMenuBarHeight / windowSize.y)));
    ImGui::SetNextWindowPos(vec2(0.0f, parMenuBarHeight));
    ImGui::Begin("Trajectory drawing", parOpen, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_MenuBar);
    DrawMenuBar();

    if (ImGui::BeginTabBar("##TrajectoryDrawTabs"))
    {
        if (ImGui::BeginTabItem("Planet orbits"))
        {
            DrawPlanetOrbitTab();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Rocket trajectory"))
        {
            DrawRocketTrajectoryTab();
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}

void TrajectoryDrawEditor::DrawMenuBar()
{
    if (ImGui::BeginMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("Save"))
            {
                PlanetOrbitDrawConfig::Instance().Save();
                RocketTrajectoryDrawConfig::Instance().Save();
            }
            ImGui::EndMenu();
        }

        ImGui::EndMenuBar();
    }
}

void DrawOrbitalTrajectoryDrawEditor(bool* parOpen, float parMenuBarHeight)
{
    static TrajectoryDrawEditor editor;
    editor.DrawEditor(parOpen, parMenuBarHeight);
}
} // namespace ImGUITools
} // namespace ECSEngine
