#pragma once

#include "Common/Singleton.h"
#include "Math/MathSerialization.h"
#include "TrajectoryDrawColor.h"

namespace ECSEngine
{
class RocketTrajectoryDrawConfig : public Singleton<RocketTrajectoryDrawConfig>
{
public:
    void Initialize();
    void Save() const;
    void ClampValues();

    u32 SampleCount() const { return FSampleCount; }
    float HyperbolaTimeCap() const { return FHyperbolaTimeCap; }
    float BurnVectorScale() const { return FBurnVectorScale; }
    float MarkerSize() const { return FMarkerSize; }
    float NodeCircleRadiusFraction() const { return FNodeCircleRadiusFraction; }
    float BurnStartCircleRadiusFraction() const { return FBurnStartCircleRadiusFraction; }

    u32 CoastColorPacked() const { return PackDrawColor(FCoastColor); }
    u32 PostBurnColorPacked() const { return PackDrawColor(FPostBurnColor); }
    u32 BurnVectorColorPacked() const { return PackDrawColor(FBurnVectorColor); }
    u32 PeriapsisColorPacked() const { return PackDrawColor(FPeriapsisColor); }
    u32 ApoapsisColorPacked() const { return PackDrawColor(FApoapsisColor); }
    u32 NodeCircleColorPacked() const { return PackDrawColor(FNodeCircleColor); }
    u32 BurnStartCircleColorPacked() const { return PackDrawColor(FBurnStartCircleColor); }

    SERIALIZE()
    {
        PROPERTYFIELD(CoastColor, DrawColorFromAbgr(0xFFFFFF00u));
        PROPERTYFIELD(PostBurnColor, DrawColorFromAbgr(0xFF44FF88u));
        PROPERTYFIELD(BurnVectorColor, DrawColorFromAbgr(0xFF00FFFFu));
        PROPERTYFIELD(PeriapsisColor, DrawColorFromAbgr(0xFF00FF00u));
        PROPERTYFIELD(ApoapsisColor, DrawColorFromAbgr(0xFF0000FFu));
        PROPERTYFIELD(NodeCircleColor, vec4(1.f, 1.f, 1.f, 1.f));
        PROPERTYFIELD(BurnStartCircleColor, vec4(1.f, 0.55f, 0.15f, 1.f));
        PROPERTYFIELD(SampleCount, 128u);
        PROPERTYFIELD(HyperbolaTimeCap, 600.f);
        PROPERTYFIELD(BurnVectorScale, 1.f);
        PROPERTYFIELD(MarkerSize, 10.f);
        PROPERTYFIELD(NodeCircleRadiusFraction, 0.015f);
        PROPERTYFIELD(BurnStartCircleRadiusFraction, 0.008f);
    }

    vec4 FCoastColor = DrawColorFromAbgr(0xFFFFFF00u);
    vec4 FPostBurnColor = DrawColorFromAbgr(0xFF44FF88u);
    vec4 FBurnVectorColor = DrawColorFromAbgr(0xFF00FFFFu);
    vec4 FPeriapsisColor = DrawColorFromAbgr(0xFF00FF00u);
    vec4 FApoapsisColor = DrawColorFromAbgr(0xFF0000FFu);
    vec4 FNodeCircleColor = vec4(1.f, 1.f, 1.f, 1.f);
    vec4 FBurnStartCircleColor = vec4(1.f, 0.55f, 0.15f, 1.f);

    u32 FSampleCount = 128;
    float FHyperbolaTimeCap = 600.f;
    float FBurnVectorScale = 1.f;
    float FMarkerSize = 10.f;
    float FNodeCircleRadiusFraction = 0.015f;
    float FBurnStartCircleRadiusFraction = 0.008f;
};
} // namespace ECSEngine
