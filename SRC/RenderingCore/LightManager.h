#pragma once
#include "Common/Singleton.h"

namespace ECSEngine
{
namespace Rendering
{
namespace LightManager
{
void Initialize();
void Shutdown();

void SetupSunLight(const vec4& parSunPosition, const vec4& parLightColor, const vec4& parAmbientColor, float parIntensity, bool parbCastShadows);

void ShiftLights(const vec3& Delta);
void UpdateLights();
} // namespace LightManager
} // namespace Rendering
} // namespace ECSEngine