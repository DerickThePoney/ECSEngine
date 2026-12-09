#pragma once
#include "GFXRepresentationManager.h"

namespace ECSEngine
{
namespace Rendering
{
class GFXRepresentationProxy
{
    DECLARE_POOL_ALLOCATED(GFXRepresentationProxy, MemoryCategory::Render);

public:
    GFXRepresentationProxy();
    ~GFXRepresentationProxy();

    void Initialise(const GFXRepresentationInitialiser& parInitialise);
    void Cleanup();

    std::pair<bool, bool> IsGFXSelectedOrHighlighted() const;

    template<typename T>
    void PushMessage(u32 parKey, const T& parData, const float parTime) const
    {
        AssertRelease(FId != -1);
        GFXRepresentationManager::Instance().PushMessage(FId, parKey, parData, parTime);
    }

    u32 Id() const { return FId; }

private:
    u32 FId = -1;
};
} // namespace Rendering
} // namespace ECSEngine
