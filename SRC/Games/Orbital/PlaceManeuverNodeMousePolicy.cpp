#include "stdafx.h"

#include "PlaceManeuverNodeMousePolicy.h"

#include "Common/CameraHelpers.h"
#include "Common/CameraManager.h"
#include "Common/GenericMessageIdentifiers.h"
#include "Common/GenericMessageManager.h"
#include "Common/InputManager.h"
#include "Common/IntersectionRoutines.h"
#include "PlaceManeuverNodeMessage.h"
#include "RenderingCore/DrawCommands.h"
#include "RenderingCore/GLFWDisplayWindowHandler.h"
#include "RocketTrajectoryDrawerSystem.h"

namespace ECSEngine
{
namespace
{
constexpr float PathHoverPixelRadius = 10.f;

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
    // Keep the closest hit inside the pixel radius. A farther segment never replaces a nearer one.
    const float maxPixelDistSq = PathHoverPixelRadius * PathHoverPixelRadius;
    float bestPixelDistSq = maxPixelDistSq;
    bool bFound = false;

    for (const TrajectoryPolyline& line : polylines)
    {
        const u32 count = (u32)line.FPoints.size();
        // Periapsis and apoapsis crosses have no sample times. The dashed post-burn path is a preview, not a place to put the node.
        if (count < 2 || line.FTimes.size() != count || line.FbDashed)
            continue;

        // A closed coast also tests the span from the last sample back to the first.
        const u32 segmentCount = line.FbClosed ? count : count - 1u;
        for (u32 index = 0; index < segmentCount; ++index)
        {
            const u32 next = (index + 1u) % count;
            float segmentT = 0.f;
            vec3 onSegment;
            // Point on this span nearest the camera ray. segmentT is 0 at the first sample and 1 at the next.
            Intersection::ClosestRaySegment(ray, Segment3D(line.FPoints[index], line.FPoints[next]), segmentT, onSegment);

            vec2 screen;
            // Points behind the camera have no screen position.
            if (!ProjectToScreen(camera, aspectRatio, windowSize, onSegment, screen))
                continue;

            const float pixelDistSq = LengthSq(screen - mouse);
            if (pixelDistSq >= bestPixelDistSq)
                continue;

            bestPixelDistSq = pixelDistSq;
            outPosition = onSegment;
            // Blend the two sample times by where the hit sits on the span.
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
    // Drop last frame's hit first. ImGui marks the mouse used, and a click on the rocket window must not pick the path.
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
            // These polylines were built during the previous Render, because UIUpdate runs before it.
            const Ray3D ray = GetCameraRayFromMouseInput(*camera, aspectRatio, windowSize, mouse);
            FbHasPathHover = FindPathHover(ray, *camera, aspectRatio, windowSize, mouse, FTrajectoryDrawer->Polylines(), FPathHoverPosition, FPathHoverTime);
        }
    }

    // 2- Draw ghost (debug to start with). Submitted from DrawDebug on the debug pass.
    // TODO PROPER GHOST DRAWING PASS

    // 3- Left button released: tell the rocket manager the time along the path under the cursor.
    if (FPlaceNodeInputCommand.Evaluate())
    {
        PlaceManeuverNodeMessage* message = new PlaceManeuverNodeMessage();
        message->FPathHoverTime = FPathHoverTime;

        GenericMessageManager::Instance().PushMessage<GenericMessageId::PLACE_MANEUVER_NODE, PlaceManeuverNodeMessage>(message);
    }
}

void PlaceManeuverNodeMousePolicy::DrawDebug(Rendering::DrawCommandBuffer* buffer, const Rendering::MaterialInstanceHandle& material) const
{
    // Temporary stand-in for the node ghost: a magenta sphere on the hovered path point.
    if (!IsActivated() || !FbHasPathHover || buffer == nullptr)
        return;

    buffer->DrawDebugSphere(material, FPathHoverPosition, 150.f, 0xFFFF00FFu);
}

void PlaceManeuverNodeMousePolicy::VirtualDeactivate()
{
    parent_type::VirtualDeactivate();
}

} // namespace ECSEngine
