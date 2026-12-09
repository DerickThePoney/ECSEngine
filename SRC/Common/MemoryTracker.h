#pragma once
#include "LiveBlocksMallocMap.h"
#include "MemoryCategories.h"

namespace ECSEngine
{
struct MemoryCategoryTracker
{
    u32 LiveBytes = 0;
    u32 LiveCount = 0;
    u32 RetainedBytes = 0;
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

    static void CopyCategoryTotals(MemoryCategoryTracker* outTotals, u32 count);
    static const char* CategoryName(u32 index);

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