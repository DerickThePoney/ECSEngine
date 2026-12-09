#include "stdafx.h"

#include "MemoryTracker.h"


#include <cstdio>
#include <new>

namespace ECSEngine
{

MemoryTracker& MemoryTracker::Instance()
{
    static MemoryTracker s_instance;
    return s_instance;
}

MemoryTracker::~MemoryTracker()
{
    ReportAllocationIssues();
}

thread_local int FDepth = 0;
void* MemoryTracker::Allocate(u32 Size, u32 Category, bool bRetainedCapacity, void* RetAddr)
{
    void* Result = malloc(Size);

    // Prevent reentrancy
    if (Result == nullptr || FDepth > 0)
    {
        return Result;
    }

    FDepth++;
    FAllocationMap.RecordAllocation(Result, Size, Category, bRetainedCapacity, RetAddr);
    FDepth--;

    return Result;
}

void MemoryTracker::Free(void* Ptr)
{
    if (Ptr == nullptr)
        return;

    // if FDepth > 0 it probably means the Ptr isn't needed to be recorded
    if (FDepth > 0)
    {
        free(Ptr);
        return;
    }

    ++FDepth;
    bool bSuccess = FAllocationMap.FreeRecord(Ptr);
    AssertRelease(bSuccess);
    if (bSuccess)
        free(Ptr);
    --FDepth;
}

void MemoryTracker::ReportAllocationIssues()
{
    u32 LeakedAllocationSize = FAllocationMap.ReportLeaksSize();
#ifndef ABSOLUTELY_NOT_ASSERT
    if (LeakedAllocationSize != 0)
    {
        std::fprintf(stderr, "Leaked Allocations !! Size: %u\n", LeakedAllocationSize);
        __debugbreak();
    }
#else
    (void)LeakedAllocationSize;
#endif
}

thread_local int GRetainedDepth = 0;

void MemoryTracker::PushRetainedCapacity()
{
    ++GRetainedDepth;
}
void MemoryTracker::PopRetainedCapacity()
{
    --GRetainedDepth;
}
bool MemoryTracker::RetainedCapacityActive()
{
    return GRetainedDepth > 0;
}

} // namespace ECSEngine

void* operator new(std::size_t count)
{
    void* ptr = ECSEngine::MemoryTracker::Instance().Allocate(static_cast<u32>(count), 0, ECSEngine::MemoryTracker::RetainedCapacityActive(), _ReturnAddress());
    if (ptr == nullptr)
        throw std::bad_alloc();
    return ptr;
}

void* operator new[](std::size_t count)
{
    return ::operator new(count);
}

void operator delete(void* ptr) noexcept
{
    ECSEngine::MemoryTracker::Instance().Free(ptr);
}

void operator delete[](void* ptr) noexcept
{
    ECSEngine::MemoryTracker::Instance().Free(ptr);
}

void operator delete(void* ptr, std::size_t) noexcept
{
    ECSEngine::MemoryTracker::Instance().Free(ptr);
}

void operator delete[](void* ptr, std::size_t) noexcept
{
    ECSEngine::MemoryTracker::Instance().Free(ptr);
}
