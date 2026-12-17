#pragma once

namespace ECSEngine
{
struct MainOptions
{
    bool IsUsingEditor = false;
    bool NoSound = false;
#ifndef COMPILE_FINAL
    bool NoDatapack = false;
    bool AssetsDirectoryOverridden = false;
    bool SharedAssetsDirectoryOverridden = false;
    bool ForceShaderCompilation = false;
#endif
};
extern MainOptions Options;
extern void ReadMainCommandLine(int argc, char** argv);

namespace Configuration
{
extern const char* AssetsDirectory;
extern const char* SharedAssetsDirectory;
extern const char* SoundsDirectory;
extern const char* AssetsDatapackDirectory;
extern const char* SoundDatapackDirectory;
} // namespace Configuration

bool InitialiseGlobalCache();
void DestroyGlobalCache();
} // namespace ECSEngine