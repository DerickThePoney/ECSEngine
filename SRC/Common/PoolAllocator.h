#pragma once
#include "Common/Types.h"
#include "MemoryTracker.h"

#include <list>

namespace ECSEngine
{
template<typename T>
struct PtrType
{
    T* AsPtr() { return reinterpret_cast<T*>(&FData); }
    const T* AsPtr() const { return reinterpret_cast<T*>(&FData); }

private:
    alignas(T) u8 FData[sizeof(T)];
};

template<typename T, u32 ChunkSize>
struct Chunk
{
    T* AsPtr(u32 idx)
    {
        AssertRelease(idx < ChunkSize);
        return FChunk[idx].AsPtr();
    }
    const T* AsPtr(u32 idx) const
    {
        AssertRelease(idx < ChunkSize);
        return FChunk[idx].AsPtr();
    }

private:
    alignas(T) PtrType<T> FChunk[ChunkSize];
};

template<class T, u32 ChunkSize, MemoryCategory Category>
class PoolAllocator
{
    static_assert(ChunkSize > 0, "Impossible de pooler avec des chunks de taille 0");
    using pooled_type = T;
    using ChunkIndexPair = std::pair<u32, u32>;
    using FreeBlock = std::pair<u32, u32>;

public:
    PoolAllocator();
    ~PoolAllocator();

    void* Allocate(const u32 parNumber);
    void Free(void* parPtr, const u32 parNumber);

private:
    void* FindContiguousAllocationSpot(const u32 parNumber);

    ChunkIndexPair GetChunkAndIndexNumberForPtr(void* parPtr);

    void GrowOneChunk();

private:
    std::map<u32, std::list<FreeBlock>> FFreeBlocks;
    std::vector<Chunk<pooled_type, ChunkSize>*> FChunks;
};

template<class T, u32 ChunkSize, MemoryCategory Category>
PoolAllocator<T, ChunkSize, Category>::PoolAllocator()
{
}

template<class T, u32 ChunkSize, MemoryCategory Category>
PoolAllocator<T, ChunkSize, Category>::~PoolAllocator()
{
    forrange(i, 0, FChunks.size()) delete FChunks[i];
}

template<class T, u32 ChunkSize, MemoryCategory Category>
void* PoolAllocator<T, ChunkSize, Category>::Allocate(const u32 parNumber)
{
    AlwaysCheckedAssert(parNumber < ChunkSize);
    AlwaysCheckedAssert(parNumber > 0);

    RetainedCapacityScope retained;
    MemoryCategoryScope categoryScope(Category);

    return FindContiguousAllocationSpot(parNumber);
}

template<class T, u32 ChunkSize, MemoryCategory Category>
void PoolAllocator<T, ChunkSize, Category>::Free(void* parPtr, const u32 parNumber)
{
    if (parPtr == nullptr)
        return;

    RetainedCapacityScope retained;
    MemoryCategoryScope categoryScope(Category);

    ChunkIndexPair foundPosition = GetChunkAndIndexNumberForPtr(parPtr);
    AssertRelease((foundPosition.first != -1) && (foundPosition.second != -1));

    AssertRelease((ChunkSize - foundPosition.second) >= parNumber);

    FreeBlock newFreeBlock(foundPosition.second, foundPosition.second + parNumber - 1);
    AssertRelease(newFreeBlock.first < ChunkSize && newFreeBlock.second < ChunkSize);

    AssertRelease(FFreeBlocks.find(foundPosition.first) != FFreeBlocks.end());
    std::list<FreeBlock>& chunkFreeBlocks = FFreeBlocks[foundPosition.first];
    auto itFound = chunkFreeBlocks.end();
    bool needToAdd = false;
    bool found = false;
    for (auto it = chunkFreeBlocks.begin(); it != chunkFreeBlocks.end(); ++it)
    {
        FreeBlock& currentFreeBlock = *it;
        AssertRelease(newFreeBlock.first < currentFreeBlock.first || newFreeBlock.first > currentFreeBlock.second);
        AssertRelease(newFreeBlock.second < currentFreeBlock.first || newFreeBlock.second > currentFreeBlock.second);

        if (newFreeBlock.second < currentFreeBlock.first)
        {
            if ((newFreeBlock.second + 1) == currentFreeBlock.first)
            {
                currentFreeBlock.first = newFreeBlock.first;
                found = true;
                break;
            }
            else
            {
                itFound = it;
                needToAdd = true;
                found = true;
                break;
            }
        }
        else if (newFreeBlock.first > currentFreeBlock.second)
        {
            if ((newFreeBlock.first) == (currentFreeBlock.second + 1))
            {
                currentFreeBlock.second = newFreeBlock.second;
                found = true;
                break;
            }
        }
        else
        {
            AssertNotReached();
        }
    }

    if (needToAdd || !found)
        chunkFreeBlocks.insert(itFound, newFreeBlock);
}

template<class T, u32 ChunkSize, MemoryCategory Category>
std::pair<u32, u32> PoolAllocator<T, ChunkSize, Category>::GetChunkAndIndexNumberForPtr(void* parPtr)
{
    forrange(i, 0, FChunks.size())
    {
        const std::ptrdiff_t diff = reinterpret_cast<T*>(parPtr) - FChunks[i]->AsPtr(0);
        if (diff >= 0 && diff < ChunkSize)
            return { (u32)i, (u32)diff };
    }

    return { -1, -1 };
}

template<class T, u32 ChunkSize, MemoryCategory Category>
void* PoolAllocator<T, ChunkSize, Category>::FindContiguousAllocationSpot(const u32 parNumber)
{
    AlwaysCheckedAssert(parNumber < ChunkSize);
    AlwaysCheckedAssert(parNumber > 0);

    if (parNumber > ChunkSize)
        return nullptr;

    bool foundSpot = false;
    std::list<FreeBlock>::iterator itFound;
    u32 chunkId = -1;
    foreachitem(chunkFreeBlocks, FFreeBlocks)
    {
        if (chunkFreeBlocks.second.size() < parNumber)
            continue;

        auto itInList = chunkFreeBlocks.second.begin();
        itFound = chunkFreeBlocks.second.end();
        foundSpot = false;
        chunkId = chunkFreeBlocks.first;

        for (; itInList != chunkFreeBlocks.second.end(); ++itInList)
        {
            FreeBlock& currentFreeBlock = *itInList;
            if ((currentFreeBlock.second - currentFreeBlock.first + 1) >= parNumber)
            {
                foundSpot = true;
                itFound = itInList;
                break;
            }
        }

        if (foundSpot)
            break;
    }

    if (!foundSpot)
    {
        chunkId = (u32)FChunks.size();
        GrowOneChunk();
        itFound = FFreeBlocks[chunkId].begin();
    }

    void* result = FChunks[chunkId]->AsPtr(itFound->first);

    std::list<FreeBlock>& freeBlocksToRemove = FFreeBlocks[chunkId];

    if ((itFound->second - itFound->first + 1) == parNumber)
    {
        freeBlocksToRemove.erase(itFound);
    }
    else
    {
        itFound->first = itFound->first + parNumber;
        AssertRelease(itFound->second >= itFound->first);
    }

    return result;
}

template<class T, u32 ChunkSize, MemoryCategory Category>
void PoolAllocator<T, ChunkSize, Category>::GrowOneChunk()
{
    RetainedCapacityScope retained;
    MemoryCategoryScope categoryScope(Category);

    const u32 chunkId = (u32)FChunks.size();
    FChunks.push_back(new Chunk<T, ChunkSize>());

    std::list<FreeBlock> newFreeblocks;
    FreeBlock newFreeBlock = { 0, ChunkSize - 1 };
    newFreeblocks.push_back(newFreeBlock);
    AssertRelease((newFreeblocks.begin()->second - newFreeblocks.begin()->first + 1) == ChunkSize);
    FFreeBlocks.insert_or_assign(chunkId, newFreeblocks);
}

#define DECLARE_POOL_ALLOCATED_CUSTOM_CHUNK_SIZE(TYPE, CHUNK_SIZE, CATEGORY)                                                                                                       \
public:                                                                                                                                                                            \
    static PoolAllocator<TYPE, CHUNK_SIZE, CATEGORY> sPool##TYPE;                                                                                                                  \
    static void* operator new(std::size_t count)                                                                                                                                   \
    {                                                                                                                                                                              \
        return TYPE::sPool##TYPE.Allocate((u32)(count / sizeof(TYPE)));                                                                                                            \
    }                                                                                                                                                                              \
    static void operator delete(void* ptr, std::size_t count)                                                                                                                      \
    {                                                                                                                                                                              \
        TYPE::sPool##TYPE.Free(ptr, (u32)(count / sizeof(TYPE)));                                                                                                                  \
    }                                                                                                                                                                              \
    static void* operator new[](std::size_t count)                                                                                                                                 \
    {                                                                                                                                                                              \
        return TYPE::sPool##TYPE.Allocate((u32)(count / sizeof(TYPE)));                                                                                                            \
    }                                                                                                                                                                              \
    static void operator delete[](void* ptr, std::size_t count)                                                                                                                    \
    {                                                                                                                                                                              \
        TYPE::sPool##TYPE.Free(ptr, (u32)(count / sizeof(TYPE)));                                                                                                                  \
    }                                                                                                                                                                              \
                                                                                                                                                                                   \
private:

#define TEMPLATE_POOL_ALLOCATED_CUSTOM_CHUNK_SIZE(TYPE, TEMPLATE, CHUNK_SIZE, CATEGORY)                                                                                            \
public:                                                                                                                                                                            \
    using ThisType = TYPE<TEMPLATE>;                                                                                                                                               \
    static inline PoolAllocator<ThisType, CHUNK_SIZE, CATEGORY> sPool##TYPE##TEMPLATE = PoolAllocator<ThisType, CHUNK_SIZE, CATEGORY>();                                           \
    static void* operator new(std::size_t count)                                                                                                                                   \
    {                                                                                                                                                                              \
        return ThisType::sPool##TYPE##TEMPLATE.Allocate((u32)(count / sizeof(ThisType)));                                                                                          \
    }                                                                                                                                                                              \
    static void operator delete(void* ptr, std::size_t count)                                                                                                                      \
    {                                                                                                                                                                              \
        ThisType::sPool##TYPE##TEMPLATE.Free(ptr, (u32)(count / sizeof(ThisType)));                                                                                                \
    }                                                                                                                                                                              \
    static void* operator new[](std::size_t count)                                                                                                                                 \
    {                                                                                                                                                                              \
        return ThisType::sPool##TYPE##TEMPLATE.Allocate((u32)(count / sizeof(ThisType)));                                                                                          \
    }                                                                                                                                                                              \
    static void operator delete[](void* ptr, std::size_t count)                                                                                                                    \
    {                                                                                                                                                                              \
        ThisType::sPool##TYPE##TEMPLATE.Free(ptr, (u32)(count / sizeof(ThisType)));                                                                                                \
    }                                                                                                                                                                              \
                                                                                                                                                                                   \
private:

#define IMPLEMENT_POOL_ALLOCATED_CUSTOM_CHUNK_SIZE(TYPE, CHUNK_SIZE, CATEGORY)                                                                                                     \
    PoolAllocator<TYPE, CHUNK_SIZE, CATEGORY> TYPE::sPool##TYPE = PoolAllocator<TYPE, CHUNK_SIZE, CATEGORY>();
#define IMPLEMENT_POOL_ALLOCATED_INTERNAL_CUSTOM_CHUNK_SIZE(PARENT, TYPE, CHUNK_SIZE, CATEGORY)                                                                                    \
    PoolAllocator<PARENT::TYPE, CHUNK_SIZE, CATEGORY> PARENT::TYPE::sPool##TYPE = PoolAllocator<PARENT::TYPE, CHUNK_SIZE, CATEGORY>();

#define DECLARE_POOL_ALLOCATED(TYPE, CATEGORY) DECLARE_POOL_ALLOCATED_CUSTOM_CHUNK_SIZE(TYPE, 1024, CATEGORY)
#define TEMPLATE_POOL_ALLOCATED(TYPE, TEMPLATE, CATEGORY) TEMPLATE_POOL_ALLOCATED_CUSTOM_CHUNK_SIZE(TYPE, TEMPLATE, 1024, CATEGORY)
#define IMPLEMENT_POOL_ALLOCATED(TYPE, CATEGORY) IMPLEMENT_POOL_ALLOCATED_CUSTOM_CHUNK_SIZE(TYPE, 1024, CATEGORY)
#define IMPLEMENT_POOL_ALLOCATED_INTERNAL(PARENT, TYPE, CATEGORY) IMPLEMENT_POOL_ALLOCATED_INTERNAL_CUSTOM_CHUNK_SIZE(PARENT, TYPE, 1024, CATEGORY)

} // namespace ECSEngine
