#pragma once
#include "Common/PoolAllocator.h"

namespace ECSEngine
{
struct VisualEffectDescriptor
{
    DECLARE_POOL_ALLOCATED(VisualEffectDescriptor, MemoryCategory::Render);
};
} // namespace ECSEngine