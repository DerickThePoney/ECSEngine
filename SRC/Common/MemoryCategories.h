#pragma once
#include "Types.h"

namespace ECSEngine
{
enum class MemoryCategory : u32
{
#define SET_MEMORY_CATEGORY(X) X,
#include "MemoryCategory.inl"
#undef SET_MEMORY_CATEGORY
};
} // namespace ECSEngine