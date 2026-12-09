#include "stdafx.h"

#include "Framebuffer.h"
namespace ECSEngine
{
namespace Rendering
{

IMPLEMENT_POOL_ALLOCATED(FramebufferInstance, MemoryCategory::Render);

FramebufferInstance::FramebufferInstance(const FramebufferSizeType::Type parSizeType, const uvec2 parSize)
    : FFramebufferSizeType(parSizeType)
    , FSize(parSize)
{
}

FramebufferInstance::~FramebufferInstance()
{
    Destroy();
}

uvec2 FramebufferInstance::Size() const
{
    return FSize;
}

bool FramebufferInstance::ShouldResizeWithScreen() const
{
    return FFramebufferSizeType == FramebufferSizeType::SCREEN;
}

void FramebufferInstance::InitFramebuffer()
{
    FFramebufferHandle = bgfx::createFrameBuffer((u8)FAttachments.size(), FAttachments.data(), true);
    AssertRelease(bgfx::isValid(FFramebufferHandle));
}

void FramebufferInstance::Destroy()
{
    if (!bgfx::isValid(FFramebufferHandle))
        return;
    bgfx::destroy(FFramebufferHandle);
    FFramebufferHandle.idx = bgfx::kInvalidHandle;
    FAttachments.clear();
    FFBAttachementsInfos.clear();
}

void FramebufferInstance::AddAttachement(bool parHasMips,
      u16 parNumLayers,
      bgfx::TextureFormat::Enum parFormat,
      u64 parFlags,
      bgfx::Access::Enum parAccess /*= bgfx::Access::Write*/,
      uint16_t parLayer /*= 0*/,
      uint16_t parMip /*= 0*/)
{
    FBAttachmentInfos infos;
    infos.parHasMips = parHasMips;
    infos.parNumLayers = parNumLayers;
    infos.parFormat = parFormat;
    infos.parFlags = parFlags;
    infos.parAccess = parAccess;
    infos.parLayer = parLayer;
    infos.parMip = parMip;
    FFBAttachementsInfos.push_back(infos);

    bgfx::TextureHandle handle = bgfx::createTexture2D(FSize.x, FSize.y, parHasMips, parNumLayers, parFormat, parFlags);
    AssertRelease(bgfx::isValid(handle));
    u32 idx = (u32)FAttachments.size();
    FAttachments.resize(FAttachments.size() + 1);

    // Attachment::init is (handle, access, layer, numLayers, mip, flags).
    // Default flags are BGFX_ATTACHMENT_AUTO_GEN_MIPS, which is invalid for depth attachments.
    const bool isDepth = parFormat > bgfx::TextureFormat::UnknownDepth;
    const uint8_t resolveFlags = (parHasMips && !isDepth) ? BGFX_ATTACHMENT_AUTO_GEN_MIPS : BGFX_ATTACHMENT_NONE;
    FAttachments[idx].init(handle, parAccess, parLayer, parNumLayers, parMip, resolveFlags);
}

bool FramebufferInstance::ResizeIFN(const uvec2 parNewSize)
{
    if (!ShouldResizeWithScreen() || parNewSize == FSize)
        return false;

    SetSize(parNewSize);
    std::vector<FBAttachmentInfos> attachementsInfos = FFBAttachementsInfos;
    Destroy();

    foreachitemconst(att, attachementsInfos) { AddAttachement(att.parHasMips, att.parNumLayers, att.parFormat, att.parFlags, att.parAccess, att.parLayer, att.parMip); }
    InitFramebuffer();
    return true;
}

const bgfx::TextureHandle FramebufferInstance::GetTextureHandle(u32 parAttachment)
{
    if (parAttachment < FAttachments.size())
    {
        return FAttachments[parAttachment].handle;
    }
    bgfx::TextureHandle res;
    res.idx = bgfx::kInvalidHandle;
    return res;
}

} // namespace Rendering
} // namespace ECSEngine
