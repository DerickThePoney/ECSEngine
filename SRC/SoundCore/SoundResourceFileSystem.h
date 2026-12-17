#pragma once
#include "Common/Singleton.h"

namespace ECSEngine
{
namespace SoundResources
{
bool InitializeCache();
void DestroyCache();
} // namespace SoundResources

class ResourceCache;

class SoundResourceCache final : public Singleton<SoundResourceCache>
{
public:
    SoundResourceCache();

    ~SoundResourceCache();

public:
    ResourceCache* FCache;
};

} // namespace ECSEngine