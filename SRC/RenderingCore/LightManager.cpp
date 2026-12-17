#include "stdafx.h"

#include "LightManager.h"

namespace ECSEngine
{
namespace Rendering
{

class LightManagerSingleton : public Singleton<LightManagerSingleton>
{
public:
    void Initialize();
    void Shutdown();

    void SetupSunLight(const vec4& parSunPosition, const vec4& parLightColor, const vec4& parAmbientColor, float parIntensity, bool parbCastShadows);

    void ShiftLights(const vec3& Delta);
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

void LightManagerSingleton::Initialize()
{
    FSunLight.FSunUniform = bgfx::createUniform("u_SunLight", bgfx::UniformFreq::Frame, bgfx::UniformType::Vec4, 4);
    AssertRelease(bgfx::isValid(FSunLight.FSunUniform));
}

void LightManagerSingleton::Shutdown()
{
    bgfx::destroy(FSunLight.FSunUniform);
}

void LightManagerSingleton::SetupSunLight(const vec4& parSunPosition, const vec4& parLightColor, const vec4& parAmbientColor, float parIntensity, bool parbCastShadows)
{
    FSunLight.FSunPosition = parSunPosition;
    FSunLight.FLightColor = parLightColor;
    FSunLight.FAmbientColor = parAmbientColor;
    FSunLight.FIntensity = parIntensity;
    FSunLight.FbCastShadows = parbCastShadows;
    FSunLight.FbActive = true;
}

void LightManagerSingleton::ShiftLights(const vec3& Delta)
{
    // shift sun light
    FSunLight.FSunPosition += vec4::MakeHomogeneousDirectionVec4(Delta);
}

void LightManagerSingleton::UpdateLights()
{
    UpdateSunLight();
}

void LightManagerSingleton::UpdateSunLight()
{
    AssertRelease(bgfx::isValid(FSunLight.FSunUniform));
    vec4 UniformArray[4];
    UniformArray[0] = FSunLight.FSunPosition;
    UniformArray[1] = FSunLight.FLightColor;
    UniformArray[2] = FSunLight.FAmbientColor;
    UniformArray[3].x = FSunLight.FIntensity;
    UniformArray[3].y = (FSunLight.FbActive) ? 1.f : 0.f;
    UniformArray[3].z = (FSunLight.FbCastShadows) ? 1.f : 0.f;
    bgfx::setFrameUniform(FSunLight.FSunUniform, &UniformArray[0], 4);
}

namespace LightManager
{
void Initialize()
{
    LightManagerSingleton::CreateIFP();
    LightManagerSingleton::Instance().Initialize();
}

void Shutdown()
{
    LightManagerSingleton::Instance().Shutdown();
    LightManagerSingleton::Destroy();
}

void SetupSunLight(const vec4& parSunPosition, const vec4& parLightColor, const vec4& parAmbientColor, float parIntensity, bool parbCastShadows)
{
    LightManagerSingleton::Instance().SetupSunLight(parSunPosition, parLightColor, parAmbientColor, parIntensity, parbCastShadows);
}

void ShiftLights(const vec3& Delta)
{
    LightManagerSingleton::Instance().ShiftLights(Delta);
}

void UpdateLights()
{
    LightManagerSingleton::Instance().UpdateLights();
}

} // namespace LightManager

} // namespace Rendering
} // namespace ECSEngine
