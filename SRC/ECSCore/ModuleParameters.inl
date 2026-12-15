#ifdef DECLARING_PARAMETERS
#include "Common/RenderingHandles.h"
#include "ECSGameplay_Common/CircularGridAccessor.h"
#include "EntityId.h"
namespace ECSEngine
{
namespace Rendering
{
class MeshHandle;
}
namespace ModuleParameters
{
#endif

DECLARE_MODULE_PARAMETER(Position, vec3)
DECLARE_MODULE_PARAMETER(Velocity, vec3)
DECLARE_MODULE_PARAMETER(Orientation, quat)
DECLARE_MODULE_PARAMETER(EulerAnglesXYZ, vec3)
DECLARE_MODULE_PARAMETER(Mesh, Rendering::MeshHandle)
DECLARE_MODULE_PARAMETER(OwnerId, EntityId)
DECLARE_MODULE_PARAMETER(TargetId, EntityId)
DECLARE_MODULE_PARAMETER(GridAccessor, CircularGridAccessor)
DECLARE_MODULE_PARAMETER(DetachedPartHandle, u32)

#ifdef DECLARING_PARAMETERS
}
} // namespace ECSEngine
#endif
