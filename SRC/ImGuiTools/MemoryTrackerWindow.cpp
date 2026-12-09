#include "stdafx.h"

#include "MemoryTrackerWindow.h"

#include "Common/MemoryTracker.h"

namespace ECSEngine
{
namespace ImGUITools
{
void DrawMemoryTrackerWindow(bool* parOpen)
{
    MemoryCategoryTracker totals[static_cast<u32>(MemoryCategory::LENGTH)]{};
    MemoryTracker::CopyCategoryTotals(totals, static_cast<u32>(MemoryCategory::LENGTH));

    if (!ImGui::Begin("Memory", parOpen, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::End();
        return;
    }

    if (ImGui::BeginTable("MemoryCategories", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
    {
        ImGui::TableSetupColumn("Category");
        ImGui::TableSetupColumn("Live bytes");
        ImGui::TableSetupColumn("Live count");
        ImGui::TableSetupColumn("Retained");
        ImGui::TableHeadersRow();

        for (u32 i = 0; i < static_cast<u32>(MemoryCategory::LENGTH); ++i)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(MemoryTracker::CategoryName(i));
            ImGui::TableSetColumnIndex(1);
            ImGui::Text("%u", totals[i].LiveBytes);
            ImGui::TableSetColumnIndex(2);
            ImGui::Text("%u", totals[i].LiveCount);
            ImGui::TableSetColumnIndex(3);
            ImGui::Text("%u", totals[i].RetainedBytes);
        }
        ImGui::EndTable();
    }

    ImGui::End();
}
} // namespace ImGUITools
} // namespace ECSEngine
