#include "stdafx.h"

#include "TrajectoryPolyline.h"

#include "Common/CameraManager.h"
#include "RenderingCore/BGFXRenderingBackend.h"
#include "RenderingCore/DrawCommands.h"
#include "RenderingCore/GLFWDisplayWindowHandler.h"
#include "RenderingCore/MaterialManager.h"

namespace ECSEngine
{
void SubmitTrajectoryPolylines(const std::vector<TrajectoryPolyline>& polylines)
{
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
    buffer->SetViewTranform(camera->GetWorldViewMatrix(), camera->GetProjectionMatrix(Rendering::GLFWDisplayWindowHandler::Instance().AspectRatio()));

    const Rendering::MaterialInstanceHandle material = Rendering::MaterialManager::CreateMaterialInstanceIFN("materials\\vertexcolormaterial.material");
    for (const TrajectoryPolyline& line : polylines)
    {
        if (line.FPoints.size() < 2)
            continue;
        buffer->DrawLines(material, line.FPoints.data(), (u32)line.FPoints.size(), line.FColor, line.FbClosed);
    }

    buffer->Submit();
    buffer->clear();
    Rendering::BGFXRenderingBackend::Instance().ReleaseCommandBuffer(buffer);
}
} // namespace ECSEngine
