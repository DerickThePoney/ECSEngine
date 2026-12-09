#include "stdafx.h"

#include "LiveBlocksMallocMap.h"

#include "CallStack.h"

#include <cstdio>

// clang-format off
#include <windows.h>
#include <dbghelp.h>
// clang-format on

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

bool LiveBlocksMallocMap::RecordAllocation(void* Ptr, u32 Size, u32 Category, bool bRetainedCapacity, void* RetAddr)
{
    std::scoped_lock<std::mutex> lock_guard(FLock);

    if (FFreeList == EmptyBucketGuard)
    {
        if (!GrowCapacity())
        {
            AssertNotReachedMsg("Not enough memory !!");
            return false;
        }
        AssertRelease(FFreeList != EmptyBucketGuard);
    }

    u64 PointerHash = HashPointer(Ptr);
    u32 Bucket = BucketIndex(PointerHash);

    u32 CurrentBlockIndex = FFreeList;
    LiveBlock& BlockToFill = FData[FFreeList];
    BlockToFill.Ptr = Ptr;
    BlockToFill.RetAddr = RetAddr;
    BlockToFill.Size = Size;
    BlockToFill.CategoryIndex = Category;
    BlockToFill.bRetainedCapacity = bRetainedCapacity;

    FFreeList = BlockToFill.Next;

    // insert in current list
    BlockToFill.Next = FBuckets[Bucket];
    FBuckets[Bucket] = CurrentBlockIndex;

    return true;
}

bool LiveBlocksMallocMap::FreeRecord(void* Ptr, u32& OutCategory, u32& OutSize, bool& OutRetained)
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
    OutCategory = CurrentBlock.CategoryIndex;
    OutSize = CurrentBlock.Size;
    OutRetained = CurrentBlock.bRetainedCapacity;
    CurrentBlock.Reset();
    CurrentBlock.Next = FFreeList;
    FFreeList = BlockIndex;

    return true;
}

u32 LiveBlocksMallocMap::ReportLeaksSize()
{
    struct CallerGroup
    {
        void* RetAddr = nullptr;
        u32 Count = 0;
        u32 TotalSize = 0;
    };
    constexpr u32 kMaxGroups = 128;
    CallerGroup groups[kMaxGroups]{ };
    u32 groupCount = 0;
    u32 droppedBytes = 0;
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
            for (; slot < groupCount; ++slot)
            {
                if (groups[slot].RetAddr == block.RetAddr)
                    break;
            }
            if (slot == groupCount)
            {
                if (groupCount == kMaxGroups)
                {
                    droppedBytes += block.Size;
                    continue;
                }
                groups[groupCount++] = { block.RetAddr, 1, block.Size };
            }
            else
            {
                groups[slot].Count++;
                groups[slot].TotalSize += block.Size;
            }
        }
    }

    for (u32 i = 1; i < groupCount; ++i)
    {
        CallerGroup key = groups[i];
        u32 j = i;
        while (j > 0 && groups[j - 1].TotalSize < key.TotalSize)
        {
            groups[j] = groups[j - 1];
            --j;
        }
        groups[j] = key;
    }

    if (!CallStack::AreSymbolsInitialized())
        CallStack::InitializeSymbols();

    HANDLE process = CallStack::GetCurrentProcessHandle();
    char symbolBuffer[sizeof(SYMBOL_INFO) + MAX_SYM_NAME];
    PSYMBOL_INFO symbol = reinterpret_cast<PSYMBOL_INFO>(symbolBuffer);
    symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
    symbol->MaxNameLen = MAX_SYM_NAME;

    forrange(i, 0, groupCount)
    {
        const CallerGroup& group = groups[i];
        DWORD64 displacement = 0;
        DWORD lineDisplacement = 0;
        IMAGEHLP_LINE64 lineInfo{ };
        lineInfo.SizeOfStruct = sizeof(IMAGEHLP_LINE64);
        const DWORD64 addr = reinterpret_cast<DWORD64>(group.RetAddr) - 4;

        const char* name = "?";
        if (SymFromAddr(process, addr, &displacement, symbol) && symbol->Name != nullptr)
            name = symbol->Name;

        std::fprintf(stderr, "%u bytes  x%u  %s", group.TotalSize, group.Count, name);
        if (SymGetLineFromAddr64(process, addr, &lineDisplacement, &lineInfo) && lineInfo.FileName != nullptr)
            std::fprintf(stderr, "  %s:%lu\n", lineInfo.FileName, lineInfo.LineNumber);
        else
            std::fprintf(stderr, "  %p\n", group.RetAddr);
    }

    if (droppedBytes != 0)
        std::fprintf(stderr, "%u bytes from callers past the cap\n", droppedBytes);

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