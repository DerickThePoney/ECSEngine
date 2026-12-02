#include "stdafx.h"

#include "TrajectoryPolyline.h"

#include <cmath>

#include "Common/CameraManager.h"
#include "RenderingCore/BGFXRenderingBackend.h"
#include "RenderingCore/DrawCommands.h"
#include "RenderingCore/GLFWDisplayWindowHandler.h"
#include "RenderingCore/MaterialManager.h"

namespace ECSEngine
{
namespace
{
constexpr float DashLengthPixels = 12.f;
constexpr float DashGapPixels = 8.f;

bool ProjectToScreen(const Camera& camera, float aspectRatio, const uvec2& windowSize, const vec3& world, vec2& outScreen)
{
    const mat4 viewProj = camera.GetProjectionMatrix(aspectRatio) * camera.GetWorldViewMatrix();
    const vec4 clip = viewProj * vec4(world.x, world.y, world.z, 1.f);
    if (clip.w <= 1e-4f)
        return false;

    const float invW = 1.f / clip.w;
    const float ndcX = clip.x * invW;
    const float ndcY = clip.y * invW;
    outScreen.x = (ndcX * 0.5f + 0.5f) * (float)windowSize.x;
    outScreen.y = (1.f - (ndcY * 0.5f + 0.5f)) * (float)windowSize.y;
    return true;
}

float WrapPhase(float cursor, float period)
{
    const float phase = cursor - period * std::floor(cursor / period);
    if (phase < 0.f)
        return phase + period;
    return phase;
}

struct DashStrip
{
    std::vector<vec3> FPoints;
    u32 FColor = 0;
};

// Walk the polyline in pixels and emit 12 px strokes separated by 8 px gaps. DrawLines has no dash, so each stroke is its own strip.
void AppendDashedStrips(const TrajectoryPolyline& line, const Camera& camera, float aspectRatio, const uvec2& windowSize, std::vector<DashStrip>& strips)
{
    SCOPED_PROFILE(Trajectory_AppendDashes);

    const u32 count = (u32)line.FPoints.size();
    if (count < 2)
        return;

    const float period = DashLengthPixels + DashGapPixels;
    const u32 segmentCount = line.FbClosed ? count : count - 1u;

    DashStrip dash;
    dash.FColor = line.FColor;
    bool bBuilding = false;
    float cursor = 0.f;

    auto Flush = [&]()
    {
        if (dash.FPoints.size() >= 2)
            strips.push_back(std::move(dash));
        dash = DashStrip{};
        dash.FColor = line.FColor;
        bBuilding = false;
    };

    for (u32 index = 0; index < segmentCount; ++index)
    {
        const vec3& a = line.FPoints[index];
        const vec3& b = line.FPoints[(index + 1u) % count];

        vec2 screenA;
        vec2 screenB;
        if (!ProjectToScreen(camera, aspectRatio, windowSize, a, screenA) || !ProjectToScreen(camera, aspectRatio, windowSize, b, screenB))
        {
            Flush();
            continue;
        }

        const float length = Length(screenB - screenA);
        if (length < 1e-3f)
            continue;

        float local = 0.f;
        while (local < length)
        {
            const float phase = WrapPhase(cursor, period);
            const bool bOn = phase < DashLengthPixels;
            const float untilBoundary = bOn ? (DashLengthPixels - phase) : (period - phase);
            float step = length - local;
            if (untilBoundary < step)
                step = untilBoundary;
            if (step <= 1e-4f)
                break;

            if (bOn)
            {
                const float u0 = local / length;
                const float u1 = (local + step) / length;
                if (!bBuilding)
                {
                    dash.FPoints.push_back(a + (b - a) * u0);
                    bBuilding = true;
                }
                dash.FPoints.push_back(a + (b - a) * u1);
            }
            else if (bBuilding)
            {
                Flush();
            }

            local += step;
            cursor += step;
        }
    }

    Flush();
}
} // namespace

void SubmitTrajectoryPolylines(const std::vector<TrajectoryPolyline>& polylines)
{
    SCOPED_PROFILE(SubmitTrajectoryPolylines);

    bool bAny = false;
    for (const TrajectoryPolyline& line : polylines)
    {
        if (line.FPoints.size() >= 2)
        {
            bAny = true;
            break;
        }
    }
    if (!bAny)
        return;

    Rendering::DrawCommandBuffer* buffer = Rendering::BGFXRenderingBackend::Instance().CreateCommandBuffer(Rendering::RenderPassId::GEOMETRY_PASS);
    const u32 camId = CameraManager::Instance().CreateCameraIFN("GameplayCamera");
    Camera* camera = CameraManager::Instance().GetCamera(camId);
    AssertRelease(camera != nullptr);
    const float aspectRatio = Rendering::GLFWDisplayWindowHandler::Instance().AspectRatio();
    const uvec2 windowSize = Rendering::GLFWDisplayWindowHandler::Instance().GetSize();
    buffer->SetViewTranform(camera->GetWorldViewMatrix(), camera->GetProjectionMatrix(aspectRatio));

    const Rendering::MaterialInstanceHandle material = Rendering::MaterialManager::CreateMaterialInstanceIFN("materials\\vertexcolormaterial.material");
    // Strips keep their points until Submit copies them. DrawLines only stores the pointer.
    std::vector<DashStrip> dashStrips;
    const bool bCanDash = windowSize.x > 0 && windowSize.y > 0;
    {
        SCOPED_PROFILE(Trajectory_DrawSolidLines);
        for (const TrajectoryPolyline& line : polylines)
        {
            if (line.FPoints.size() < 2 || (line.FbDashed && bCanDash))
                continue;
            buffer->DrawLines(material, line.FPoints.data(), (u32)line.FPoints.size(), line.FColor, line.FbClosed);
        }
    }

    {
        SCOPED_PROFILE(Trajectory_BuildDashStrips);
        if (bCanDash)
        {
            for (const TrajectoryPolyline& line : polylines)
            {
                if (line.FPoints.size() < 2 || !line.FbDashed)
                    continue;
                AppendDashedStrips(line, *camera, aspectRatio, windowSize, dashStrips);
            }
        }
    }

    {
        SCOPED_PROFILE(Trajectory_DrawDashStrips);
        for (const DashStrip& strip : dashStrips)
            buffer->DrawLines(material, strip.FPoints.data(), (u32)strip.FPoints.size(), strip.FColor, false);
    }

    {
        SCOPED_PROFILE(Trajectory_SubmitBuffer);
        buffer->Submit();
    }
    buffer->clear();
    Rendering::BGFXRenderingBackend::Instance().ReleaseCommandBuffer(buffer);
}
} // namespace ECSEngine
