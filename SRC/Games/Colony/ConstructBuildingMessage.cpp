#include "stdafx.h"

#include "ConstructBuildingMessage.h"

namespace ECSEngine
{
IMPLEMENT_POOL_ALLOCATED_CUSTOM_CHUNK_SIZE(ConstructBuildingMessage, ConstructBuildingMessage::PoolSize, MemoryCategory::Gameplay);
}
