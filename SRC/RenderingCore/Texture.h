#pragma once
#include "Common/PoolAllocator.h"
#include "Common/RefCountedObject.h"

namespace ECSEngine
{
namespace Rendering
{
class TextureDescriptor;
//----------------------------------------------------------------
//          Texture
//----------------------------------------------------------------
class Texture : public RefCountedObject
{
    DECLARE_POOL_ALLOCATED(Texture, MemoryCategory::Render);

public:
    Texture(const TextureDescriptor* parTextureDescriptor, const std::string& parTextureName);
    ~Texture();

    void SetTextureData_IKnowWhatImDoing(bgfx::TextureHandle parHandle, bgfx::TextureInfo parInfo);
    void Load();
    void LoadFromTextureFile(u64 parFlags);
    void Unload();
    bool Valid() const;

    const bgfx::TextureHandle& Handle() const { return FHandle; }
    const bgfx::TextureInfo& Info() const { return FInfo; }

    const TextureDescriptor* Descriptor() const { return FTextureDescriptor; }
    const std::string& TextureName() const { return FTextureName; }

private:
    const TextureDescriptor* FTextureDescriptor;
    const std::string& FTextureName;

    bgfx::TextureHandle FHandle;
    bgfx::TextureInfo FInfo;
};
} // namespace Rendering
} // namespace ECSEngine
