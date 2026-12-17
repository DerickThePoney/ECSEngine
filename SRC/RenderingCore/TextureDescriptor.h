#pragma once
#include "Common/PoolAllocator.h"
#include "Common/RefCountedObject.h"
namespace ECSEngine
{
namespace Rendering
{

// TEXTURE AND SAMPLER FLAGS MUST BE DEALT WITH DIFFERENTLY --> NEEDS AN ASSOCIATION WITH THEIR BGFXCOUNTER PART PLEASE
namespace TextureFlags
{
enum Type
{
#define TEXTURE_FLAG(name, value) name
#include "TextureFlags.inl"
#undef TEXTURE_FLAG
};

u64 ConvertToTextureFlags(const std::vector<std::string>& parFlagList);
void ConvertToTextureFlagsList(const u64 parFlags, std::vector<std::string>& parFlagList);
} // namespace TextureFlags

namespace SamplerFlags
{
enum Type
{
#define SAMPLER_FLAG(name, value) name
#include "SamplerFlags.inl"
#undef SAMPLER_FLAG
};
u64 ConvertToSamplerFlags(const std::vector<std::string>& parFlagList);
void ConvertToSamplerFlagsList(const u64 parFlags, std::vector<std::string>& parFlagList);
} // namespace SamplerFlags

//----------------------------------------------------------------
//          TextureDescriptor
//----------------------------------------------------------------
class TextureDescriptor : public RefCountedObject
{
    DECLARE_POOL_ALLOCATED(TextureDescriptor, MemoryCategory::Render);

public:
    TextureDescriptor();
    TextureDescriptor(const std::string& parTextureFile, const u64 parFlags, const bool parMipMap, const bool parLinear);
    ~TextureDescriptor();

    const std::string& TextureFile() const { return FTextureFile; }
    u64 Flags() const { return FFlags; }
    bool MipMaps() const { return FMipMap; }
    bool Linear() const { return FLinear; }
    bool NormalMap() const { return FNormalMap; }

    LOAD()
    {
        ar(PROPERTY(TextureFile), PROPERTY(MipMap));

        std::vector<std::string> textureFlags, samplerFlags;
        ar(NAMEDPROPERTY("TextureFlags", textureFlags), NAMEDPROPERTY("SamplerFlags", samplerFlags));

        PROPERTYFIELD(Linear, false);
        PROPERTYFIELD(NormalMap, false);

        FFlags = 0;
        FFlags |= TextureFlags::ConvertToTextureFlags(textureFlags);
        FFlags |= SamplerFlags::ConvertToSamplerFlags(samplerFlags);
    }

    SAVE()
    {
        ar(PROPERTY(TextureFile), PROPERTY(MipMap));

        std::vector<std::string> textureFlags, samplerFlags;
        TextureFlags::ConvertToTextureFlagsList(FFlags, textureFlags);
        SamplerFlags::ConvertToSamplerFlagsList(FFlags, samplerFlags);

        ar(NAMEDPROPERTY("TextureFlags", textureFlags), NAMEDPROPERTY("SamplerFlags", samplerFlags));

        PROPERTYFIELD(Linear, false);
        PROPERTYFIELD(NormalMap, false);
    }

protected:
#ifdef PERFORM_SECURITY_CHECKS
    bool CheckTextureDescriptor();
#endif

private:
    std::string FTextureFile;
    u64 FFlags;
    bool FMipMap;
    bool FLinear = false;
    bool FNormalMap = false;
};
} // namespace Rendering
} // namespace ECSEngine
