#pragma once
#include "ECSCore/UIController.h"

namespace ECSEngine
{
namespace UI
{
class RocketUIController : public UIController
{
protected:
    void VirtualUpdate() override;

public:
    void DrawDebug(Rendering::DrawCommandBuffer* buffer, const Rendering::MaterialInstanceHandle& material) const;

private:
    vec3 FTransferBurn = vec3(0.f);
    vec3 FSASTargetOrigin;
    vec3 FSASTargetDirection;

    bool FHasTransferBurn = false;
    bool FDrawSASTarget = true;
    bool FHasSASTargetDraw = false;
    float FOriginBubbleRadius = 2000.f;
};
} // namespace UI
} // namespace ECSEngine