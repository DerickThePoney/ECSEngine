#pragma once
#include "Common/PoolAllocator.h"

namespace ECSEngine
{
struct PlaceManeuverNodeMessage
{
    static constexpr u32 PoolSize = 32;
    DECLARE_POOL_ALLOCATED_CUSTOM_CHUNK_SIZE(PlaceManeuverNodeMessage, PoolSize, MemoryCategory::Gameplay);

public:
    double FPathHoverTime = 0.0;
};
} // namespace ECSEngine