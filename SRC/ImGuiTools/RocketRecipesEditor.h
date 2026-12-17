#pragma once

namespace ECSEngine
{
namespace ImGUITools
{
using DrawRocketRecipesEditorFn = void (*)(bool* parOpen, float parMenuBarHeight);

void SetRocketRecipesEditorDrawer(DrawRocketRecipesEditorFn fn);
bool HasRocketRecipesEditor();
void DrawRocketRecipesEditor(bool* parOpen, float parMenuBarHeight);
} // namespace ImGUITools
} // namespace ECSEngine
