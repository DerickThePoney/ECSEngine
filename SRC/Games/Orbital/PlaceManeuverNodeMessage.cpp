#include "stdafx.h"

#include "PlaceManeuverNodeMessage.h"

namespace ECSEngine
{
IMPLEMENT_POOL_ALLOCATED_CUSTOM_CHUNK_SIZE(PlaceManeuverNodeMessage, PlaceManeuverNodeMessage::PoolSize, MemoryCategory::Gameplay);
}