#pragma once
#include "LiveBlocksMallocMap.h"

namespace ECSEngine
{
enum class MemoryCategory : u32
{
#define SET_MEMORY_CATEGORY(X) X,
#include "MemoryCategory.inl"
#undef SET_MEMORY_CATEGORY(X)
};

class MemoryTracker
{
public:
    static MemoryTracker& Instance();

    ~MemoryTracker();

    void* Allocate(u32 Size, u32 Category, bool bRetainedCapacity, void* RetAddr);
    void Free(void* Ptr);

    static void PushRetainedCapacity();
    static void PopRetainedCapacity();
    static bool RetainedCapacityActive();

    static void PushCategory(MemoryCategory category);
    static void PopCategory();
    static MemoryCategory ActiveCategory();

private:
    void ReportAllocationIssues();

private:
    LiveBlocksMallocMap FAllocationMap;
};

struct RetainedCapacityScope
{
    RetainedCapacityScope() { MemoryTracker::PushRetainedCapacity(); }
    ~RetainedCapacityScope() { MemoryTracker::PopRetainedCapacity(); }
};

struct MemoryCategoryScope
{
    explicit MemoryCategoryScope(MemoryCategory category) { MemoryTracker::PushCategory(category); }
    ~MemoryCategoryScope() { MemoryTracker::PopCategory(); }
};
} // namespace ECSEngine