#pragma once

#include "Math/MathFunctions.h"
#include "Math/Vector.h"

namespace ECSEngine
{
// DrawLines copies this u32 into a Uint8 color. On little-endian that memory order is R, G, B, A, so the packed value is ABGR.
inline u32 PackDrawColor(const vec4& rgba)
{
    const auto channel = [](float value) -> u32
    {
        return (u32)Clamp(value * 255.f + 0.5f, 0.f, 255.f);
    };

    const u32 r = channel(rgba.x);
    const u32 g = channel(rgba.y);
    const u32 b = channel(rgba.z);
    const u32 a = channel(rgba.w);
    return (a << 24) | (b << 16) | (g << 8) | r;
}

inline vec4 DrawColorFromAbgr(u32 abgr)
{
    return vec4(float(abgr & 0xFFu) / 255.f, float((abgr >> 8) & 0xFFu) / 255.f, float((abgr >> 16) & 0xFFu) / 255.f, float((abgr >> 24) & 0xFFu) / 255.f);
}
} // namespace ECSEngine
