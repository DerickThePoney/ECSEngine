#include "stdafx.h"

#include "LightManager.h"

namespace ECSEngine
{
namespace Rendering
{
void LightManager::Initialize()
{
    FSunLight.FSunUniform = bgfx::createUniform("u_SunLight", bgfx::UniformFreq::Frame, bgfx::UniformType::Vec4, 4);
    AssertRelease(bgfx::isValid(FSunLight.FSunUniform));
}

void LightManager::Shutdown()
{
    bgfx::destroy(FSunLight.FSunUniform);
}

void LightManager::SetupSunLight(const vec4& parSunPosition, const vec4& parLightColor, const vec4& parAmbientColor, float parIntensity, bool parbCastShadows)
{
    FSunLight.FSunPosition = parSunPosition;
    FSunLight.FLightColor = parLightColor;
    FSunLight.FAmbientColor = parAmbientColor;
    FSunLight.FIntensity = parIntensity;
    FSunLight.FbCastShadows = parbCastShadows;
    FSunLight.FbActive = true;
}

void LightManager::UpdateLights()
{
    UpdateSunLight();
}

void LightManager::UpdateSunLight()
{
    AssertRelease(bgfx::isValid(FSunLight.FSunUniform));
    vec4 UniformArray[4];
    UniformArray[0] = FSunLight.FSunPosition;
    UniformArray[1] = FSunLight.FLightColor;
    UniformArray[2] = FSunLight.FAmbientColor;
    UniformArray[3].x = FSunLight.FIntensity;
    UniformArray[3].y = (FSunLight.FbActive) ? 1.f : 0.f;
    UniformArray[3].z = (FSunLight.FbCastShadows) ? 1.f : 0.f;
    bgfx::setUniform(FSunLight.FSunUniform, &UniformArray[0], 4);
}
} // namespace Rendering
} // namespace ECSEngine
