#include "stdafx.h"

#include "PlaceManeuverNodeMousePolicy.h"

#include "Common/CameraHelpers.h"
#include "Common/CameraManager.h"
#include "Common/GenericMessageIdentifiers.h"
#include "Common/GenericMessageManager.h"
#include "Common/InputManager.h"
#include "PlaceManeuverNodeMessage.h"
#include "RenderingCore/DrawCommands.h"
#include "RenderingCore/GLFWDisplayWindowHandler.h"
#include "RocketTrajectoryDrawerSystem.h"

namespace ECSEngine
{
namespace
{
constexpr float PathHoverPixelRadius = 10.f;

float ClosestRaySegment(const vec3& rayOrigin, const vec3& rayDirection, const vec3& segStart, const vec3& segEnd, float& outSegmentT, vec3& outOnSegment)
{
    const vec3 seg = segEnd - segStart;
    const vec3 fromStart = rayOrigin - segStart;
    const float a = LengthSq(rayDirection);
    const float e = LengthSq(seg);
    constexpr float epsilon = 1e-6f;

    float rayT = 0.f;
    float segmentT = 0.f;
    if (a <= epsilon && e <= epsilon)
    {
        rayT = 0.f;
        segmentT = 0.f;
    }
    else if (a <= epsilon)
    {
        rayT = 0.f;
        segmentT = Clamp(Dot(seg, fromStart) / e, 0.f, 1.f);
    }
    else if (e <= epsilon)
    {
        segmentT = 0.f;
        rayT = Max(-Dot(rayDirection, fromStart) / a, 0.f);
    }
    else
    {
        const float b = Dot(rayDirection, seg);
        const float c = Dot(rayDirection, fromStart);
        const float f = Dot(seg, fromStart);
        const float denom = a * e - b * b;
        if (denom > epsilon)
            rayT = (b * f - c * e) / denom;
        else
            rayT = 0.f;
        rayT = Max(rayT, 0.f);

        segmentT = (b * rayT + f) / e;
        if (segmentT < 0.f)
        {
            segmentT = 0.f;
            rayT = Max(-c / a, 0.f);
        }
        else if (segmentT > 1.f)
        {
            segmentT = 1.f;
            rayT = Max((b - c) / a, 0.f);
        }
    }

    outSegmentT = segmentT;
    outOnSegment = segStart + seg * segmentT;
    const vec3 onRay = rayOrigin + rayDirection * rayT;
    return LengthSq(onRay - outOnSegment);
}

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

bool FindPathHover(const Ray3D& ray,
      const Camera& camera,
      float aspectRatio,
      const uvec2& windowSize,
      const vec2& mouse,
      const std::vector<TrajectoryPolyline>& polylines,
      vec3& outPosition,
      double& outTime)
{
    const float maxPixelDistSq = PathHoverPixelRadius * PathHoverPixelRadius;
    float bestPixelDistSq = maxPixelDistSq;
    bool bFound = false;

    for (const TrajectoryPolyline& line : polylines)
    {
        const u32 count = (u32)line.FPoints.size();
        if (count < 2 || line.FTimes.size() != count)
            continue;

        const u32 segmentCount = line.FbClosed ? count : count - 1u;
        for (u32 index = 0; index < segmentCount; ++index)
        {
            const u32 next = (index + 1u) % count;
            float segmentT = 0.f;
            vec3 onSegment;
            ClosestRaySegment(ray.FOrigin, ray.FDirection, line.FPoints[index], line.FPoints[next], segmentT, onSegment);

            vec2 screen;
            if (!ProjectToScreen(camera, aspectRatio, windowSize, onSegment, screen))
                continue;

            const float pixelDistSq = LengthSq(screen - mouse);
            if (pixelDistSq >= bestPixelDistSq)
                continue;

            bestPixelDistSq = pixelDistSq;
            outPosition = onSegment;
            outTime = line.FTimes[index] + (line.FTimes[next] - line.FTimes[index]) * (double)segmentT;
            bFound = true;
        }
    }

    return bFound;
}
} // namespace

PlaceManeuverNodeMousePolicy::PlaceManeuverNodeMousePolicy()
{
    FPlaceNodeInputCommand.FMouseButton = MouseButtons::MOUSE_BUTTON_1;
    FPlaceNodeInputCommand.FInputType = EInputType::RELEASED;
}

void PlaceManeuverNodeMousePolicy::VirtualActivate()
{
    parent_type::VirtualActivate();
}

void PlaceManeuverNodeMousePolicy::VirtualUpdate()
{
    parent_type::VirtualUpdate();

    // 1- Camera ray + check against the polylines to verify if we are close + get position + time along the path.
    FbHasPathHover = false;
    bool keyboardUsed = false;
    bool mouseUsed = false;
    Input::GetInputsAlreadyUsed(keyboardUsed, mouseUsed);
    if (!mouseUsed && FTrajectoryDrawer != nullptr)
    {
        const u32 camId = CameraManager::Instance().CreateCameraIFN("GameplayCamera");
        const Camera* camera = CameraManager::Instance().GetCamera(camId);
        const uvec2 windowSize = Rendering::GLFWDisplayWindowHandler::Instance().GetSize();
        if (camera != nullptr && windowSize.x > 0 && windowSize.y > 0)
        {
            const float aspectRatio = Rendering::GLFWDisplayWindowHandler::Instance().AspectRatio();
            const vec2 mouse = Input::GetMousePosition();
            const Ray3D ray = GetCameraRayFromMouseInput(*camera, aspectRatio, windowSize, mouse);
            FbHasPathHover = FindPathHover(ray, *camera, aspectRatio, windowSize, mouse, FTrajectoryDrawer->Polylines(), FPathHoverPosition, FPathHoverTime);
        }
    }

    // 2- Draw ghost (debug to start with). Submitted from DrawDebug on the debug pass.
    // TODO PROPER GHOST DRAWING PASS

    // 3- Evaluate input command and send message with necessary data for the rocket manager to consume
    if (FPlaceNodeInputCommand.Evaluate())
    {
        PlaceManeuverNodeMessage* message = new PlaceManeuverNodeMessage();
        message->FPathHoverTime = FPathHoverTime;

        GenericMessageManager::Instance().PushMessage<GenericMessageId::PLACE_MANEUVER_NODE, PlaceManeuverNodeMessage>(message);
    }
}

void PlaceManeuverNodeMousePolicy::DrawDebug(Rendering::DrawCommandBuffer* buffer, const Rendering::MaterialInstanceHandle& material) const
{
    if (!IsActivated() || !FbHasPathHover || buffer == nullptr)
        return;

    buffer->DrawDebugSphere(material, FPathHoverPosition, 150.f, 0xFFFF00FFu);
}

void PlaceManeuverNodeMousePolicy::VirtualDeactivate()
{
    parent_type::VirtualDeactivate();
}

} // namespace ECSEngine
