#include "stdafx.h"

#include "RocketDetachedPartsManager.h"

namespace ECSEngine
{

void RocketDetachedPartsManager::OnFrameStart()
{
// Clear Handles generator and check that everything has been used
#ifdef PERFORM_SECURITY_CHECKS
    foreachitemconst(part, FDetachedParts)
    {
        AssertRelease(part.bUsed);
    }
#endif

    FDetachedParts.clear();
}

RocketDetachedPartHandle RocketDetachedPartsManager::PushDetachedParts(RocketPartGroup&& Group)
{
    RocketDetachedPartHandle res = FDetachedParts.size();

    FDetachedParts.push_back(DetachedPart{ .Group = std::move(Group) });

    return res;
}

RocketPartGroup&& RocketDetachedPartsManager::RetrieveDetachedParts(RocketDetachedPartHandle Handle)
{
    AssertRelease(Handle < FDetachedParts.size());
    AssertRelease(!FDetachedParts[Handle].bUsed);
    FDetachedParts[Handle].bUsed = true;
    return std::move(FDetachedParts[Handle].Group);
}

} // namespace ECSEngine
