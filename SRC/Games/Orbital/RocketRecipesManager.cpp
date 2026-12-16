#include "stdafx.h"

#include "RocketRecipesManager.h"

#include "Common/Resource.h"
#include "Common/ResourceCache.h"
#include "Common/ResourceFileDirectoryView.h"
#include "Common/ResourceHandle.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace
{
std::string Lowercased(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

std::string SerializedRecipe(ECSEngine::RocketRecipe& recipe)
{
    std::ostringstream stream;
    {
        cereal::JSONOutputArchive archive(stream);
        archive(recipe);
    }
    return stream.str();
}
} // namespace

namespace ECSEngine
{
namespace
{
bool CanSaveDevAuthoredRecipe()
{
    const IResourceFile* fileSystem = GlobalResourceCache::Instance().FCache->GetFileSystem();
    return dynamic_cast<const ResourceFileDirectoryView*>(fileSystem) != nullptr;
}
} // namespace

void RocketRecipesManager::Initialize()
{
    FSaveFolder = getenv("LOCALAPPDATA");
    FSaveFolder += "\\ECSEngine";
    std::filesystem::create_directory(FSaveFolder);
    FSaveFolder += "\\Rockets\\";
    std::filesystem::create_directory(FSaveFolder);

    FResourceFile = new ResourceFileDirectoryView(FSaveFolder);
    FResourceFile->Open();

    LoadAllRecipes();
}

void RocketRecipesManager::Shutdown()
{
    delete FResourceFile;
}

void RocketRecipesManager::CreateNewRecipe(const std::string& Name)
{
    const std::string key = Lowercased(Name);
    AssertRelease(FRocketFileToRecipeMap.find(key) == FRocketFileToRecipeMap.end());

    RocketRecipe recipe;
    FRocketFileToRecipeMap.emplace(key, recipe);
}

bool RocketRecipesManager::HasRecipe(const std::string& Name) const
{
    return FRocketFileToRecipeMap.find(Lowercased(Name)) != FRocketFileToRecipeMap.end();
}

const RocketRecipe& RocketRecipesManager::GetRecipe(const std::string& Name) const
{
    auto itFind = FRocketFileToRecipeMap.find(Lowercased(Name));
    AssertRelease(itFind != FRocketFileToRecipeMap.end());
    return itFind->second.FRecipe;
}

RocketRecipe& RocketRecipesManager::GetRecipeForWriting(const std::string& Name)
{
    auto itFind = FRocketFileToRecipeMap.find(Lowercased(Name));
    AssertRelease(itFind != FRocketFileToRecipeMap.end());
    return itFind->second.FRecipe;
}

bool RocketRecipesManager::IsDevAuthored(const std::string& Name) const
{
    auto itFind = FRocketFileToRecipeMap.find(Lowercased(Name));
    AssertRelease(itFind != FRocketFileToRecipeMap.end());
    return itFind->second.FbDevAuthored;
}

void RocketRecipesManager::SetDevAuthored(const std::string& Name, bool devAuthored)
{
    auto itFind = FRocketFileToRecipeMap.find(Lowercased(Name));
    AssertRelease(itFind != FRocketFileToRecipeMap.end());
    itFind->second.FbDevAuthored = devAuthored;
}

bool RocketRecipesManager::NeedsSave(const std::string& Name)
{
    const std::string key = Lowercased(Name);
    auto itFind = FRocketFileToRecipeMap.find(key);
    AssertRelease(itFind != FRocketFileToRecipeMap.end());

    if (itFind->second.FbDevAuthored && !CanSaveDevAuthoredRecipe())
        return false;

    const auto snapshot = FSavedSnapshots.find(key);
    if (snapshot == FSavedSnapshots.end())
        return true;

    const auto savedDevAuthored = FSavedDevAuthored.find(key);
    if (savedDevAuthored == FSavedDevAuthored.end() || savedDevAuthored->second != itFind->second.FbDevAuthored)
        return true;

    return SerializedRecipe(itFind->second.FRecipe) != snapshot->second;
}

void RocketRecipesManager::SaveRecipe(const std::string& Name)
{
    const std::string key = Lowercased(Name);
    auto itFind = FRocketFileToRecipeMap.find(key);
    AssertRelease(itFind != FRocketFileToRecipeMap.end());

    std::string filename;
    if (itFind->second.FbDevAuthored)
    {
        if (!CanSaveDevAuthoredRecipe())
            return;

        filename = GlobalResourceCache::Instance().FCache->GetFileSystem()->GetBasePathName() + "\\DevRockets\\";
        std::filesystem::create_directory(filename);
    }
    else
    {
        filename = FSaveFolder;
    }
    filename += key + ".rocket";

    std::ofstream ofstr(filename);
    AssertRelease(ofstr.good());
    cereal::JSONOutputArchive ar(ofstr);
    ar(itFind->second.FRecipe);

    FSavedSnapshots[key] = SerializedRecipe(itFind->second.FRecipe);
    FSavedDevAuthored[key] = itFind->second.FbDevAuthored;
}

void RocketRecipesManager::SaveAllRecipes()
{
    std::vector<std::string> names;
    names.reserve(FRocketFileToRecipeMap.size());
    foreachitemconst(recipe, FRocketFileToRecipeMap) names.push_back(recipe.first);

    foreachitemconst(name, names)
    {
        if (NeedsSave(name))
            SaveRecipe(name);
    }
}

void RocketRecipesManager::LoadAllRecipes()
{
    static const std::string Wildcard = "*.rocket";
    std::vector<std::string> RocketFiles;
    FResourceFile->ListResourceFiles(Wildcard, RocketFiles);

    foreachitemconst(rocketFile, RocketFiles)
    {
        const std::filesystem::path relativePath(rocketFile);
        std::string name = relativePath.filename().string();
        const std::string suffix = ".rocket";
        if (name.size() >= suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0)
            name.erase(name.size() - suffix.size());
        name = Lowercased(name);

        const std::filesystem::path absolutePath = std::filesystem::path(FSaveFolder) / relativePath;
        std::ifstream ifstr(absolutePath);
        AssertRelease(ifstr.good());
        cereal::JSONInputArchive ar(ifstr);

        RocketRecipeRecord recipeRecord;
        ar(recipeRecord.FRecipe);

        const auto [it, bInserted] = FRocketFileToRecipeMap.emplace(name, std::move(recipeRecord));
        AssertRelease(bInserted);
        FSavedSnapshots[name] = SerializedRecipe(it->second.FRecipe);
        FSavedDevAuthored[name] = it->second.FbDevAuthored;
    }

    RocketFiles.clear();
    GlobalResourceCache::Instance().FCache->GetFileSystem()->ListResourceFiles(Wildcard, RocketFiles);

    foreachitemconst(rocketFile, RocketFiles)
    {
        const std::filesystem::path relativePath(rocketFile);
        std::string name = relativePath.filename().string();
        const std::string suffix = ".rocket";
        if (name.size() >= suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0)
            name.erase(name.size() - suffix.size());
        name = Lowercased(name);

        Resource res(rocketFile);
        std::shared_ptr<ResourceHandle> handle = GlobalResourceCache::Instance().FCache->GetResourceHandle(&res);

        ResourceBuffer buff = handle->GetResourceBuffer();
        std::istream istr(&buff, std::istream::binary);
        cereal::JSONInputArchive input(istr);

        RocketRecipeRecord recipeRecord;
        recipeRecord.FbDevAuthored = true;
        input(recipeRecord.FRecipe);

        const auto [it, bInserted] = FRocketFileToRecipeMap.emplace(name, std::move(recipeRecord));
        AssertRelease(bInserted);
        FSavedSnapshots[name] = SerializedRecipe(it->second.FRecipe);
        FSavedDevAuthored[name] = it->second.FbDevAuthored;
    }
}

} // namespace ECSEngine
