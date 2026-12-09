#pragma once

namespace ECSEngine
{
struct LiveBlock
{
    void* Ptr = nullptr;
    void* RetAddr = nullptr;
    u32 Size = 0;
    u32 CategoryIndex = 0;
    u32 Next = 0xFFFFFFFFu;
    bool bRetainedCapacity = false;

    void Reset()
    {
        Ptr = nullptr;
        RetAddr = nullptr;
        Size = 0;
        CategoryIndex = 0;
        Next = 0xFFFFFFFFu;
        bRetainedCapacity = false;
    }
};

class LiveBlocksMallocMap
{
    static constexpr u32 kBucketCount = 1u << 18;
    static constexpr u32 EmptyBucketGuard = 0xFFFFFFFFu;
    static constexpr u32 kGrowSize = 1024;

public:
    LiveBlocksMallocMap();

    ~LiveBlocksMallocMap();

    bool RecordAllocation(void* Ptr, u32 Size, u32 Category, bool bRetainedCapacity, void* RetAddr);

    bool FreeRecord(void* Ptr, u32& OutCategory, u32& OutSize, bool& OutRetained);

    u32 ReportLeaksSize();

private:
    bool GrowCapacity();

    u64 HashPointer(const void* ptr);

    u32 BucketIndex(u64 hash);

private:
    u32* FBuckets = nullptr;
    LiveBlock* FData = nullptr;
    u32 FFreeList = EmptyBucketGuard;
    u32 FCapacity = 0;

    std::mutex FLock;
};
} // namespace ECSEngine