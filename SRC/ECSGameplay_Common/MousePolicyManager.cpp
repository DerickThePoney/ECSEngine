#include "stdafx.h"

#include "MousePolicyManager.h"

namespace ECSEngine
{

void MousePolicyManager::Initialise()
{
#ifdef ENABLE_SECURITY_CHECKS
    FVirtualInitialiseCalled = false;
#endif
    VirtualInitialise();
#ifdef ENABLE_SECURITY_CHECKS
    AlwaysCheckedAssert(FVirtualInitialiseCalled);
#endif
}

void MousePolicyManager::VirtualInitialise()
{
#ifdef ENABLE_SECURITY_CHECKS
    FVirtualInitialiseCalled = true;
#endif
}

IMousePolicy* MousePolicyManager::AddMousePolicy(std::unique_ptr<IMousePolicy> parPolicy)
{
    AssertRelease(parPolicy != nullptr);
    const MousePolicyType::Type type = parPolicy->MousePolicyType();
    AlwaysCheckedAssert(FPolicyToIndex.find(type) == FPolicyToIndex.end());
    FOrderedMousePolicies.push_back(std::move(parPolicy));
    FPolicyToIndex[type] = (u32)FOrderedMousePolicies.size() - 1u;
    return FOrderedMousePolicies.back().get();
}

void MousePolicyManager::Shutdown()
{
    FOrderedMousePolicies.clear();
    FPolicyToIndex.clear();
}

void MousePolicyManager::Update()
{
    foreachitem(mousePolicy, FOrderedMousePolicies)
    {
        if (mousePolicy->IsActivated())
        {
            mousePolicy->Update();
            // only update the first mouse policy that's activated
            break;
        }
    }
}

void MousePolicyManager::ActivateMousePolicy(const MousePolicyType::Type parType)
{
    auto itFind = FPolicyToIndex.find(parType);
    AlwaysCheckedAssert(itFind != FPolicyToIndex.end());

    if (itFind != FPolicyToIndex.end())
    {
        AssertRelease(FOrderedMousePolicies[itFind->second] != nullptr);
        FOrderedMousePolicies[itFind->second]->Activate();
    }
}

void MousePolicyManager::DeactivateMousePolicy(const MousePolicyType::Type parType)
{
    auto itFind = FPolicyToIndex.find(parType);
    AlwaysCheckedAssert(itFind != FPolicyToIndex.end());

    if (itFind != FPolicyToIndex.end())
    {
        AssertRelease(FOrderedMousePolicies[itFind->second] != nullptr);
        FOrderedMousePolicies[itFind->second]->Deactivate();
    }
}

const IMousePolicy* MousePolicyManager::GetMousePolicy(const MousePolicyType::Type parType) const
{
    auto itFind = FPolicyToIndex.find(parType);
    if (itFind != FPolicyToIndex.end())
    {
        return FOrderedMousePolicies[itFind->second].get();
    }
    return nullptr;
}

IMousePolicy* MousePolicyManager::GetMousePolicy(const MousePolicyType::Type parType)
{
    auto itFind = FPolicyToIndex.find(parType);
    if (itFind != FPolicyToIndex.end())
    {
        return FOrderedMousePolicies[itFind->second].get();
    }
    return nullptr;
}

} // namespace ECSEngine
