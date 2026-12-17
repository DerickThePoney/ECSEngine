#pragma once
#include "Common/Singleton.h"
#include "RocketPartRuntime.h"

namespace ECSEngine
{
using RocketDetachedPartHandle = u32;

class RocketDetachedPartsManager : public Singleton<RocketDetachedPartsManager>
{
public:
    void OnFrameStart();

    RocketDetachedPartHandle PushDetachedParts(RocketPartGroup&& Group);
    RocketPartGroup&& RetrieveDetachedParts(RocketDetachedPartHandle Handle);

private:
    struct DetachedPart
    {
        RocketPartGroup Group;
        bool bUsed = false;
    };

    std::vector<DetachedPart> FDetachedParts;
};
} // namespace ECSEngine