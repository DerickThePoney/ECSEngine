#pragma once

namespace ECSEngine
{
class Frustum;
namespace Rendering
{
class MeshHandle;
namespace MeshFrustumCulling
{
bool CullMesh(const MeshHandle& parMeshHandle, const mat4& parLocalToWorldMatrix, const Frustum& parFrustum);
} // namespace MeshFrustumCulling

namespace DistanceCulling
{
bool ShouldDistanceCull(const vec3& parCameraPosition, const vec3& parObjectPosition, float parMaxRenderDistance);
}
} // namespace Rendering
} // namespace ECSEngine
