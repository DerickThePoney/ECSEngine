#pragma once

#include "Common/ResourceFile.h"
#include "Common/Singleton.h"
#include "RocketRecipe.h"

namespace ECSEngine
{
struct RocketRecipeRecord
{
    RocketRecipe FRecipe;
    bool FbDevAuthored = false;
};
using RocketRecipesMap = std::unordered_map<std::string, RocketRecipeRecord>;

class RocketRecipesManager : public Singleton<RocketRecipesManager>
{
public:
    void Initialize();
    void Shutdown();

    const RocketRecipesMap& GetRecipesMap() const { return FRocketFileToRecipeMap; }

    void CreateNewRecipe(const std::string& Name);
    bool HasRecipe(const std::string& Name) const;
    const RocketRecipe& GetRecipe(const std::string& Name) const;
    RocketRecipe& GetRecipeForWriting(const std::string& Name);

    bool IsDevAuthored(const std::string& Name) const;
    void SetDevAuthored(const std::string& Name, bool devAuthored);

    bool NeedsSave(const std::string& Name);
    void SaveRecipe(const std::string& Name);
    void SaveAllRecipes();

private:
    void LoadAllRecipes();

private:
    RocketRecipesMap FRocketFileToRecipeMap;
    std::unordered_map<std::string, std::string> FSavedSnapshots;
    std::unordered_map<std::string, bool> FSavedDevAuthored;

    std::string FSaveFolder;

    IResourceFile* FResourceFile;
};
} // namespace ECSEngine