#include "stdafx.h"

#include "MemoryTracker.h"

#include "Profiling.h"

#include <cstdio>
#include <new>

namespace ECSEngine
{
static constexpr const char* kMemoryCategoryNames[] = {
#define SET_MEMORY_CATEGORY(X) #X,
#include "MemoryCategory.inl"
#undef SET_MEMORY_CATEGORY
};

static MemoryCategoryTracker kMemoryCategoryTracker[static_cast<u32>(MemoryCategory::LENGTH)];
static std::mutex kMemCatLock;
template<bool bAlloc>
void TrackMemoryInCategories(u32 Size, u32 Category, bool bRetainedCapacity)
{
    std::scoped_lock<std::mutex> guard(kMemCatLock);
    MemoryCategoryTracker& tracker = kMemoryCategoryTracker[Category];
    if (bAlloc)
    {
        if (bRetainedCapacity)
        {
            tracker.RetainedBytes += Size;
        }
        else
        {
            tracker.LiveBytes += Size;
            tracker.LiveCount++;
        }
    }
    else
    {
        if (bRetainedCapacity)
        {
            tracker.RetainedBytes -= Size;
        }
        else
        {
            tracker.LiveBytes -= Size;
            tracker.LiveCount--;
        }
    }
}

static constexpr int kMaxCategoryDepth = 8;
thread_local MemoryCategory GCategoryStack[kMaxCategoryDepth];
thread_local int GCategoryDepth = 0;

void MemoryTracker::PushCategory(MemoryCategory category)
{
    AssertRelease(GCategoryDepth < kMaxCategoryDepth);
    GCategoryStack[GCategoryDepth++] = category;
}

void MemoryTracker::PopCategory()
{
    AssertRelease(GCategoryDepth > 0);
    --GCategoryDepth;
}

MemoryCategory MemoryTracker::ActiveCategory()
{
    if (GCategoryDepth == 0)
        return MemoryCategory::Uncategorised;
    return GCategoryStack[GCategoryDepth - 1];
}

void MemoryTracker::CopyCategoryTotals(MemoryCategoryTracker* outTotals, u32 count)
{
    if (count > static_cast<u32>(MemoryCategory::LENGTH))
        count = static_cast<u32>(MemoryCategory::LENGTH);

    std::scoped_lock<std::mutex> guard(kMemCatLock);
    for (u32 i = 0; i < count; ++i)
        outTotals[i] = kMemoryCategoryTracker[i];
}

const char* MemoryTracker::CategoryName(u32 index)
{
    if (index >= static_cast<u32>(MemoryCategory::LENGTH))
        return "";
    return kMemoryCategoryNames[index];
}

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
    bool bSuccess = FAllocationMap.RecordAllocation(Result, Size, Category, bRetainedCapacity, RetAddr);
    if (bSuccess)
    {
        TrackMemoryInCategories<true>(Size, Category, bRetainedCapacity);
        ALLOCN(Result, Size, kMemoryCategoryNames[Category]);
    }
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
    u32 Category = 0;
    u32 Size = 0;
    bool bRetained = false;
    bool bSuccess = FAllocationMap.FreeRecord(Ptr, Category, Size, bRetained);
    AssertRelease(bSuccess);
    if (bSuccess)
    {
        free(Ptr);
        FREEN(Ptr, kMemoryCategoryNames[Category]);
        TrackMemoryInCategories<false>(Size, Category, bRetained);
    }
    --FDepth;
}

void MemoryTracker::ReportAllocationIssues()
{
#ifdef ENABLE_MEMORY_TRACKING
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

#ifdef ENABLE_MEMORY_TRACKING

void* operator new(std::size_t count)
{
    void* ptr = ECSEngine::MemoryTracker::Instance().Allocate(
          static_cast<u32>(count), static_cast<u32>(ECSEngine::MemoryTracker::ActiveCategory()), ECSEngine::MemoryTracker::RetainedCapacityActive(), _ReturnAddress());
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

#endif
