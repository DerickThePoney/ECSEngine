#pragma once

#include "Common/Resource.h"
#include "Common/ResourceCache.h"
#include "Common/ResourceHandle.h"

#include <fstream>

namespace ECSEngine
{
template<typename T>
void SaveDrawConfig(const std::string& filename, const char* archiveName, const T& config)
{
    const std::string fullFilename = GlobalResourceCache::Instance().FCache->GetBasePath() + "\\" + filename;
    std::ofstream ofstr(fullFilename);
    cereal::JSONOutputArchive archive(ofstr);
    archive(NAMEDPROPERTY(archiveName, config));
}

template<typename T>
void LoadDrawConfigOrWriteDefault(const std::string& filename, const char* archiveName, T& config)
{
    Resource r(filename);
    if (GlobalResourceCache::Instance().FCache->FileExists(&r))
    {
        auto handle = GlobalResourceCache::Instance().FCache->GetResourceHandle(&r);
        AssertRelease(handle != nullptr);
        ResourceBuffer buff = handle->GetResourceBuffer();
        std::istream istr(&buff, std::istream::in);
        cereal::JSONInputArchive archive(istr);
        archive(NAMEDPROPERTY(archiveName, config));
    }
    else
    {
        SaveDrawConfig(filename, archiveName, config);
    }

    config.ClampValues();
}
} // namespace ECSEngine
