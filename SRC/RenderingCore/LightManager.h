#pragma once
#include "Common/Singleton.h"

namespace ECSEngine
{
namespace Rendering
{
class LightManager : public Singleton<LightManager>
{
public:
    void Initialize();
    void Shutdown();

    void SetupSunLight(const vec4& parSunPosition, const vec4& parLightColor, const vec4& parAmbientColor, float parIntensity, bool parbCastShadows);

    void UpdateLights();

private:
    void UpdateSunLight();

private:
    struct SunLight
    {
        vec4 FSunPosition;
        vec4 FLightColor;
        vec4 FAmbientColor;
        float FIntensity = 0.f;
        bool FbCastShadows = false;
        bool FbActive = false;

        bgfx::UniformHandle FSunUniform;
    };

    SunLight FSunLight;
};
} // namespace Rendering
} // namespace ECSEngine