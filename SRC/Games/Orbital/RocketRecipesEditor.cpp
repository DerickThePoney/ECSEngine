#include "stdafx.h"

#include "RocketRecipesEditor.h"

#include "RenderingCore/GLFWDisplayWindowHandler.h"
#include "RocketRecipesManager.h"

#include <algorithm>
#include <cctype>
#include <vector>

namespace ECSEngine
{
namespace ImGUITools
{
namespace
{
std::string Lowercased(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}
} // namespace

void DrawOrbitalRocketRecipesEditor(bool* parOpen, float parMenuBarHeight)
{
    if (parOpen == nullptr || !*parOpen)
        return;

    AssertRelease(RocketRecipesManager::HasInstance());
    RocketRecipesManager& manager = RocketRecipesManager::Instance();
    const RocketRecipesMap& recipes = manager.GetRecipesMap();

    std::vector<std::string> names;
    std::vector<bool> needsSave;
    bool anyDirty = false;
    auto collectRecipes = [&]()
    {
        names.clear();
        needsSave.clear();
        anyDirty = false;
        names.reserve(recipes.size());
        foreachitemconst(recipe, recipes)
            names.push_back(recipe.first);
        std::sort(names.begin(), names.end());

        needsSave.reserve(names.size());
        foreachitemconst(name, names)
        {
            const bool dirty = manager.NeedsSave(name);
            needsSave.push_back(dirty);
            anyDirty = anyDirty || dirty;
        }
    };
    collectRecipes();

    static std::string selected;
    static int pendingTab = -1;
    if (!selected.empty() && !manager.HasRecipe(selected))
        selected.clear();

    const uvec2 uwindowSize = Rendering::GLFWDisplayWindowHandler::Instance().GetSize();
    const vec2 windowSize(uwindowSize.x, uwindowSize.y);
    ImGui::SetNextWindowSize(windowSize * vec2(1.0f, 1.0f - (parMenuBarHeight / windowSize.y)));
    ImGui::SetNextWindowPos(vec2(0.0f, parMenuBarHeight));

    ImGui::Begin("Rocket recipes", parOpen, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_MenuBar);

    bool openAddRecipe = false;
    if (ImGui::BeginMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("Add recipe"))
                openAddRecipe = true;

            ImGui::Separator();
            if (ImGui::MenuItem("Save all", "Ctrl+S", false, anyDirty))
                manager.SaveAllRecipes();

            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }

    if (openAddRecipe)
        ImGui::OpenPopup("Add rocket recipe");

    if (ImGui::BeginPopup("Add rocket recipe"))
    {
        static char newName[128] = {};
        ImGui::InputText("Name", newName, sizeof(newName));
        const bool canCreate = newName[0] != '\0' && !manager.HasRecipe(newName);
        if (!canCreate)
            ImGui::BeginDisabled();
        if (ImGui::Button("Create") && canCreate)
        {
            manager.CreateNewRecipe(newName);
            selected = Lowercased(newName);
            pendingTab = 1;
            newName[0] = '\0';
            ImGui::CloseCurrentPopup();
        }
        if (!canCreate)
            ImGui::EndDisabled();
        ImGui::EndPopup();
    }

    if (recipes.size() != names.size())
        collectRecipes();

    const vec2 currentWindowSize = ImGui::GetContentRegionAvail();
    const vec2 utilityPlace = currentWindowSize - 50.0f;
    const float listProportion = 0.30f;
    const vec2 listSize = utilityPlace * vec2(listProportion, 1.0f);
    ImGui::SetCursorPosX(((currentWindowSize - utilityPlace) * 0.5f).x);
    ImGui::BeginChild(ImGui::GetID("Rocket recipes list"), listSize, true, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);

    auto drawRecipeList = [&](bool devAuthored)
    {
        for (size_t i = 0; i < names.size(); ++i)
        {
            const std::string& name = names[i];
            if (manager.IsDevAuthored(name) != devAuthored)
                continue;

            const bool dirty = needsSave[i];
            const std::string label = dirty ? name + " *" : name;

            ImGui::PushID(name.c_str());
            const float saveButtonWidth = dirty ? ImGui::CalcTextSize("Save").x + ImGui::GetStyle().FramePadding.x * 2.0f : 0.0f;
            const float spacing = dirty ? ImGui::GetStyle().ItemSpacing.x : 0.0f;
            const float rowWidth = ImGui::GetContentRegionAvail().x - saveButtonWidth - spacing;
            if (ImGui::Selectable(label.c_str(), selected == name, 0, vec2(rowWidth, 0.0f)))
                selected = name;
            if (dirty)
            {
                ImGui::SameLine();
                if (ImGui::SmallButton("Save"))
                    manager.SaveRecipe(name);
            }
            ImGui::PopID();
        }
    };

    const ImGuiTabItemFlags devTabFlags = pendingTab == 0 ? ImGuiTabItemFlags_SetSelected : 0;
    const ImGuiTabItemFlags savedTabFlags = pendingTab == 1 ? ImGuiTabItemFlags_SetSelected : 0;
    pendingTab = -1;

    if (ImGui::BeginTabBar("##RocketRecipeTabs"))
    {
        if (ImGui::BeginTabItem("Dev authored", nullptr, devTabFlags))
        {
            drawRecipeList(true);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Saved rockets", nullptr, savedTabFlags))
        {
            drawRecipeList(false);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::EndChild();
    ImGui::SameLine();

    const vec2 editorPlace = utilityPlace * vec2(1.0f - listProportion, 1.0f);
    ImGui::BeginChild(ImGui::GetID("Rocket recipe editor"), editorPlace, true, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);
    if (!selected.empty())
    {
        bool devAuthored = manager.IsDevAuthored(selected);
        if (ImGui::Checkbox("Dev authored", &devAuthored))
        {
            manager.SetDevAuthored(selected, devAuthored);
            pendingTab = devAuthored ? 0 : 1;
        }
        ImGui::Separator();
        manager.GetRecipeForWriting(selected).DrawInEditor();
    }
    ImGui::EndChild();

    ImGui::End();
}
} // namespace ImGUITools
} // namespace ECSEngine
