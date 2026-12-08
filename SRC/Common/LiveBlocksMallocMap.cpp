#include "stdafx.h"

#include "LiveBlocksMallocMap.h"

namespace ECSEngine
{

LiveBlocksMallocMap::LiveBlocksMallocMap()
{
    std::scoped_lock<std::mutex> lock_guard(FLock);
    FBuckets = reinterpret_cast<u32*>(malloc(kBucketCount * sizeof(u32)));
    AssertRelease(FBuckets != nullptr);
    forrange(i, 0, kBucketCount)
    {
        FBuckets[i] = EmptyBucketGuard;
    }
}

LiveBlocksMallocMap::~LiveBlocksMallocMap()
{
    std::scoped_lock<std::mutex> lock_guard(FLock);
    free(FData);
    free(FBuckets);
}

void LiveBlocksMallocMap::RecordAllocation(void* Ptr, u32 Size, u32 Category, bool bRetainedCapacity)
{
    std::scoped_lock<std::mutex> lock_guard(FLock);

    if (FFreeList == EmptyBucketGuard)
    {
        if (!GrowCapacity())
        {
            AssertNotReachedMsg("Not enough memory !!");
            return;
        }
        AssertRelease(FFreeList != EmptyBucketGuard);
    }

    u64 PointerHash = HashPointer(Ptr);
    u32 Bucket = BucketIndex(PointerHash);

    u32 CurrentBlockIndex = FFreeList;
    LiveBlock& BlockToFill = FData[FFreeList];
    BlockToFill.Ptr = Ptr;
    BlockToFill.Size = Size;
    BlockToFill.CategoryIndex = Category;
    BlockToFill.bRetainedCapacity = bRetainedCapacity;

    FFreeList = BlockToFill.Next;

    // insert in current list
    BlockToFill.Next = FBuckets[Bucket];
    FBuckets[Bucket] = CurrentBlockIndex;
}

bool LiveBlocksMallocMap::FreeRecord(void* Ptr)
{
    std::scoped_lock<std::mutex> lock_guard(FLock);
    u64 PointerHash = HashPointer(Ptr);
    u32 Bucket = BucketIndex(PointerHash);

    u32 PrevBlockIndex = EmptyBucketGuard;
    u32 BlockIndex = FBuckets[Bucket];
    while (BlockIndex != EmptyBucketGuard)
    {
        if (FData[BlockIndex].Ptr == Ptr)
        {
            break;
        }
        PrevBlockIndex = BlockIndex;
        BlockIndex = FData[BlockIndex].Next;
    }

    if (BlockIndex == EmptyBucketGuard)
        return false;

    LiveBlock& CurrentBlock = FData[BlockIndex];
    if (PrevBlockIndex == EmptyBucketGuard)
    {
        FBuckets[Bucket] = CurrentBlock.Next;
    }
    else
    {
        LiveBlock& PrevBlock = FData[PrevBlockIndex];
        PrevBlock.Next = CurrentBlock.Next;
    }

    CurrentBlock.Reset();
    CurrentBlock.Next = FFreeList;
    FFreeList = BlockIndex;

    return true;
}

u32 LiveBlocksMallocMap::ReportLeaksSize()
{
    struct SizeCount
    {
        u32 Size;
        u32 Count;
    };
    SizeCount counts[32]{ };
    u32 countCount = 0;
    u32 Result = 0;

    {
        std::scoped_lock<std::mutex> lock_guard(FLock);
        forrange(i, 0, FCapacity)
        {
            const LiveBlock& block = FData[i];
            if (block.Ptr == nullptr || block.bRetainedCapacity)
                continue;

            Result += block.Size;
            u32 slot = 0;
            for (; slot < countCount; ++slot)
            {
                if (counts[slot].Size == block.Size)
                    break;
            }
            if (slot == countCount && countCount < 32)
                counts[countCount++] = { block.Size, 0 };
            if (slot < countCount)
                counts[slot].Count++;
        }
    }

    forrange(i, 0, countCount) std::cout << counts[i].Size << " x " << counts[i].Count << std::endl;

    return Result;
}

bool LiveBlocksMallocMap::GrowCapacity()
{
    LiveBlock* NewData = reinterpret_cast<LiveBlock*>(realloc(FData, (FCapacity + kGrowSize) * sizeof(LiveBlock)));
    if (NewData == nullptr)
        return false;

    FData = NewData;
    AssertRelease(FData != nullptr);

    forrange(i, FCapacity, FCapacity + kGrowSize)
    {
        FData[i].Reset();
        FData[i].Next = FFreeList;
        FFreeList = i;
    }

    FCapacity += kGrowSize;
    return true;
}

u64 LiveBlocksMallocMap::HashPointer(const void* ptr)
{
    const u64 x = reinterpret_cast<uintptr_t>(ptr) >> 4;
    return x * 0x9E3779B97F4A7C15ull;
}

u32 LiveBlocksMallocMap::BucketIndex(u64 hash)
{
    return (u32)(hash >> 32) & (kBucketCount - 1);
}

} // namespace ECSEngine