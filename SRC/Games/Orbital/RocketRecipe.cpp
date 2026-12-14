#include "stdafx.h"

#include "RocketRecipe.h"

#include "ECSCore/ECSCorePropertyDrawer.h"
#include "ECSCore/EntityTemplateManager.h"

namespace ECSEngine
{
void RocketPartRecipe::FetchEntityTemplate()
{
    FEntityTemplate = EntityTemplateManager::Instance().GetEntityTemplate(FEntityTemplateName);
}

void RocketPartRecipe::DrawInEditor()
{
    EDITOR_PROPERTY_ENTITY_TEMPLATE("Rocket part template", FEntityTemplate, FEntityTemplateName);

    ImGui::SeparatorText("Part Role");
    int value = (int)FRole;
    ImGui::RadioButton("NO ROLE", &value, 0);
    ImGui::SameLine();
    ImGui::RadioButton("FUEL TANK", &value, 1);
    ImGui::SameLine();
    ImGui::RadioButton("ENGINE", &value, 2);
    FRole = (ERocketPartRole)value;

    if (FRole == ERocketPartRole::ENGINE)
    {
        EDITOR_PROPERTY_SIMPLE("Fuel tank part index", FFuelTankIndex);
    }

    ImGui::SeparatorText("Joint");
    ImGui::InputInt("ParentIndex", &FParentIndex);
    value = (int)FJointType;
    ImGui::RadioButton("NO JOINT", &value, 0);
    ImGui::SameLine();
    ImGui::RadioButton("BALL JOINT", &value, 1);
    ImGui::SameLine();
    ImGui::RadioButton("WELD JOINT", &value, 2);
    FJointType = (ERocketPartJoint)value;

    if (FJointType != ERocketPartJoint::NONE)
    {
        if (ImGui::CollapsingHeader("Joint config"))
        {
            switch (FJointType)
            {
            case ERocketPartJoint::BALL:
                FBallConfig.DrawInEditor();
                break;
            case ERocketPartJoint::WELD:
                FWeldConfig.DrawInEditor();
                break;
            }
        }

        ImGui::SeparatorText("Decoupling");
        EDITOR_PROPERTY_BOOL("Is decoupler?", FbDecoupler);
        if (FbDecoupler)
        {
            EDITOR_PROPERTY_SIMPLE("Separation speed", FSeparationSpeed);
            if (FSeparationSpeed < 0.1f)
                FSeparationSpeed = 0.1f;
        }
    }
}

namespace
{
const std::vector<RocketPartRecipe>* gStagingGroupParts = nullptr;

void DrawStagingGroup(std::string& parName, StagingGroup& parValue)
{
    if (ImGui::CollapsingHeader(parName.c_str()))
    {
        ImGui::PushID(ImGui::GetID(&parValue));
        parValue.DrawInEditor(*gStagingGroupParts);
        ImGui::PopID();
    }
}
} // namespace

void RocketRecipe::DrawInEditor()
{
    ImGui::Indent();
    if (ImGui::CollapsingHeader("Rocket parts"))
    {
        auto drawPartRecipe = [](std::string& parName, RocketPartRecipe& parValue)
        {
            if (ImGui::CollapsingHeader(parName.c_str()))
            {
                ImGui::PushID(ImGui::GetID(&parValue));
                parValue.DrawInEditor();
                ImGui::PopID();
            }
        };
        EDITOR_PROPERTY_COMPLEXVECTOR(RocketPartRecipe, "##RocketRecipe", FRocketPartRecipes, false, drawPartRecipe, false);
    }

    if (ImGui::CollapsingHeader("Staging groups"))
    {
        gStagingGroupParts = &FRocketPartRecipes;
        EDITOR_PROPERTY_COMPLEXVECTOR(StagingGroup, "##StagingGroups", FStagingGroups, false, DrawStagingGroup, false);
        gStagingGroupParts = nullptr;
    }
    ImGui::Unindent();
}

void RocketRecipe::FetchEntityTemplates()
{
    foreachitem(part, FRocketPartRecipes)
    {
        part.FetchEntityTemplate();
    }
}

void StagingGroup::DrawInEditor(const std::vector<RocketPartRecipe>& parts)
{
    if (ImGui::CollapsingHeader("Engines to activate"))
    {
        ImGui::PushID("Engines");
        std::vector<i32> ToErase;
        forrange(i, 0, FEnginesToActivate.size())
        {
            ImGui::PushID(i);
            const std::string Engine = (FEnginesToActivate[i] == -1u) ? "NONE" : std::format("{}", FEnginesToActivate[i]);
            if (ImGui::BeginCombo("Engine part index", Engine.c_str()))
            {
                forrange(j, 0, parts.size())
                {
                    if (parts[j].FRole == ERocketPartRole::ENGINE)
                    {
                        const std::string EngineToTest = std::format("{}", j);
                        bool is_selected = j == FEnginesToActivate[i];
                        if (ImGui::Selectable(EngineToTest.c_str(), is_selected))
                        {
                            FEnginesToActivate[i] = j;
                        }
                        if (is_selected)
                            ImGui::SetItemDefaultFocus();
                    }
                }

                ImGui::EndCombo();
            }
            ImGui::SameLine();
            if (ImGui::Button("Del"))
            {
                ToErase.push_back(i);
            }
            ImGui::PopID();
        }

        reverseforeachitemconst(idx, ToErase)
        {
            FEnginesToActivate.erase(FEnginesToActivate.begin() + idx);
        }

        if (ImGui::Button("Add Engine"))
        {
            FEnginesToActivate.push_back(-1);
        }
        ImGui::PopID();
    }

    if (ImGui::CollapsingHeader("Decoupler to activate"))
    {
        ImGui::PushID("Decouplers");
        std::vector<i32> ToErase;
        forrange(i, 0, FPartsToDecouple.size())
        {
            ImGui::PushID(i);
            const std::string Engine = (FPartsToDecouple[i] == -1u) ? "NONE" : std::format("{}", FPartsToDecouple[i]);
            if (ImGui::BeginCombo("Decoupler part index", Engine.c_str()))
            {
                forrange(j, 0, parts.size())
                {
                    if (parts[j].FbDecoupler)
                    {
                        const std::string Decoupler = std::format("{}", j);
                        bool is_selected = j == FPartsToDecouple[i];
                        if (ImGui::Selectable(Decoupler.c_str(), is_selected))
                        {
                            FPartsToDecouple[i] = j;
                        }
                        if (is_selected)
                            ImGui::SetItemDefaultFocus();
                    }
                }

                ImGui::EndCombo();
            }
            ImGui::SameLine();
            if (ImGui::Button("Del"))
            {
                ToErase.push_back(i);
            }
            ImGui::PopID();
        }

        reverseforeachitemconst(idx, ToErase)
        {
            FPartsToDecouple.erase(FPartsToDecouple.begin() + idx);
        }

        if (ImGui::Button("Add Decoupler"))
        {
            FPartsToDecouple.push_back(-1);
        }
        ImGui::PopID();
    }
}

} // namespace ECSEngine
