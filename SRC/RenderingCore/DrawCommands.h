#pragma once
#include "Common/PoolAllocator.h"

namespace ECSEngine
{
namespace Rendering
{
class MeshHandle;
class MaterialInstanceHandle;
class MultiPassMaterialInstanceHandle;
struct CircleFeedbackParameters;
struct CircularGridChunkFeedbackParameters;
class SkelettonPose;
class TextureHandle;

//----------------------------------------------------------------
//          IDrawCommand
//----------------------------------------------------------------
class IDrawCommand
{
public:
    IDrawCommand(const u16 parViewId)
        : FViewId(parViewId)
    {
    }
    virtual ~IDrawCommand() { }
    virtual void SubmitCommand() const = 0;

protected:
    u16 FViewId;
};

//----------------------------------------------------------------
//          DrawCommandBuffer
//----------------------------------------------------------------
class DrawCommandBuffer
{
    DECLARE_POOL_ALLOCATED(DrawCommandBuffer, MemoryCategory::Render);

public:
    DrawCommandBuffer(const u16 parViewId);
    ~DrawCommandBuffer();

    DrawCommandBuffer(const DrawCommandBuffer& other) = delete;
    DrawCommandBuffer(DrawCommandBuffer&& other) = delete;

    void operator=(const DrawCommandBuffer& other) = delete;
    void operator=(DrawCommandBuffer&& other) = delete;

    void reserve(u32 parSize);
    void clear();

    void SetDebugMarker(const std::string& parDebugMarker);

    void SetViewTranform(const mat4& parViewTransform, const mat4& parProjection);
    void DrawVertices(const vec3* parVertices,
          const u32 parVerticesSize,
          const u16* parIndices,
          const u32 parIndicesSize,
          const MaterialInstanceHandle& parMaterialInstanceHandle,
          const mat4& parTransform = mat4::Identity());
    void DrawMesh(const MeshHandle& parMeshHandle, const MaterialInstanceHandle& parMaterialInstanceHandle, const mat4& parTransform = mat4::Identity());
    void DrawMeshWithPose(const SkelettonPose* parSkelettonPose,
          const MeshHandle& parMeshHandle,
          const MaterialInstanceHandle& parMaterialInstanceHandle,
          const mat4& parTransform = mat4::Identity());
    void DrawMesh(const MeshHandle& parMeshHandle, const MultiPassMaterialInstanceHandle& parMaterialInstanceHandle, const mat4& parTransform = mat4::Identity());
    void DrawMeshWithPose(const SkelettonPose* parSkelettonPose,
          const MeshHandle& parMeshHandle,
          const MultiPassMaterialInstanceHandle& parMaterialInstanceHandle,
          const mat4& parTransform = mat4::Identity());
    void DrawAABB(const MaterialInstanceHandle& parMaterialInstanceHandle, const vec3& parMin, const vec3& parMax, const u32 parColor = 0xFFFFFFFF);
    void DrawAABBAsCube(const MaterialInstanceHandle& parMaterialInstanceHandle, const vec3& parMin, const vec3& parMax, const u32 parColor = 0xFFFFFFFF);
    void DrawOOB(const MaterialInstanceHandle& parMaterialInstanceHandle,
          const vec3& parMin,
          const vec3& parMax,
          const mat4& parTransfrom = mat4::Identity(),
          const u32 parColor = 0xFFFFFFFF);
    void DrawFrustum(const MaterialInstanceHandle& parMaterialInstanceHandle,
          const mat4& parWorldViewTransform,
          const mat4& parProjectionMatrix,
          const bool parDrawFrustumNormals /*= false*/,
          const u32 parColor /*= 0xFFFFFFFF*/,
          const u32 parNormalsColor /*= 0xFFFFFFFF*/);

    void DrawLines(const MaterialInstanceHandle& parMaterialInstanceHandle, const vec3* parVertices, const u32 parVerticesSize, const u32 parColor, const bool parClose);
    void DrawLines(const MaterialInstanceHandle& parMaterialInstanceHandle,
          const vec2* parVertices,
          const u32 parVerticesSize,
          const float parHeight,
          const u32 parColor,
          const bool parClose);
    void DrawLines(const MaterialInstanceHandle& parMaterialInstanceHandle,
          const std::vector<vec2>& parVertices,
          const u32 parVerticesSize,
          const float parHeight,
          const u32 parColor,
          const bool parClose);

    void DrawCircle(const MaterialInstanceHandle& parMaterialInstanceHandle, const CircleFeedbackParameters& parParams, const mat4& parTransform = mat4::Identity());

    void DrawDebugSphere(const MaterialInstanceHandle& parMaterialInstanceHandle, const vec3& parCenter, const float radius, const u32 parColor = 0xFFFFFFFF);
    void DrawDebugArrow(const MaterialInstanceHandle& parMaterialInstanceHandle,
          const vec3& parStart,
          const vec3& parDirection,
          const float parLength,
          const u32 parColor = 0xFFFFFFFF);

    void DrawCircularChunk(const CircularGridChunkFeedbackParameters& parParameters,
          const MaterialInstanceHandle& parMaterialInstanceHandle,
          const mat4 parTransform = mat4::Identity());

    void BlitWithMaterial(const MaterialInstanceHandle& parMaterialInstanceHandle);

    void SetSamplerUniform(const std::string& parUniformName, const TextureHandle& parHandle, const u32 parSlot);
    void SetFreeFormSamplerUniform(const std::string& parUniformName, const u32& parHandle, const u32 parSlot);
    void SetVec4Uniform(const std::string& parUniformName, const vec4& parUniformValue);
    void SetMat3Uniform(const std::string& parUniformName, const mat3& parUniformValue);
    void SetMat4Uniform(const std::string& parUniformName, const mat4& parUniformValue);

    void Submit();

private:
    std::vector<std::unique_ptr<IDrawCommand>> FCommandVector;

    u16 FViewId;
};

} // namespace Rendering
} // namespace ECSEngine
