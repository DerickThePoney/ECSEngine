#pragma once
#include "LiveBlocksMallocMap.h"

namespace ECSEngine
{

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
} // namespace ECSEngine