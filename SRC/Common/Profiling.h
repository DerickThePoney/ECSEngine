#pragma once
#include "Macros.h"
#ifdef ENABLE_PROFILING
#undef max
#include "tracy/Tracy.hpp"

#define SCOPED_PROFILE(NAME) ZoneScopedN(#NAME);
#define SCOPED_PROFILE_CLASS(CLASS, METHOD) ZoneScoped;
#define SCOPED_PROFILE_SIMPLE ZoneScoped;
#define FRAME_END FrameMark;

#else

#define SCOPED_PROFILE(NAME)
#define SCOPED_PROFILE_CLASS(CLASS, METHOD)
#define SCOPED_PROFILE_SIMPLE
#define FRAME_END
#endif

namespace ECSEngine
{
namespace Profiling
{
void StartProfiler();
void EndProfiler();
} // namespace Profiling
} // namespace ECSEngine
