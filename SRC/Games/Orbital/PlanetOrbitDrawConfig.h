#pragma once

#include "Common/Singleton.h"
#include "Math/MathSerialization.h"
#include "TrajectoryDrawColor.h"

namespace ECSEngine
{
class PlanetOrbitDrawConfig : public Singleton<PlanetOrbitDrawConfig>
{
public:
    void Initialize();
    void Save() const;
    void ClampValues();

    u32 SampleCount() const { return FSampleCount; }
    u32 RingColorPacked() const { return PackDrawColor(FRingColor); }

    SERIALIZE()
    {
        PROPERTYFIELD(RingColor, DrawColorFromAbgr(0xFF66CCFFu));
        PROPERTYFIELD(SampleCount, 64u);
    }

    vec4 FRingColor = DrawColorFromAbgr(0xFF66CCFFu);
    u32 FSampleCount = 64;
};
} // namespace ECSEngine
