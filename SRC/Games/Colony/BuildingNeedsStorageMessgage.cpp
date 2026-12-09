#include "stdafx.h"

#include "BuildingNeedsStorageMessgage.h"

namespace ECSEngine
{
IMPLEMENT_POOL_ALLOCATED_CUSTOM_CHUNK_SIZE(BuildingNeedsStorageMessage, BuildingNeedsStorageMessage::PoolSize, MemoryCategory::Gameplay);
}
