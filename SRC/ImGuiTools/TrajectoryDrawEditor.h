#pragma once

namespace ECSEngine
{
namespace ImGUITools
{
using DrawTrajectoryDrawEditorFn = void (*)(bool* parOpen, float parMenuBarHeight);

void SetTrajectoryDrawEditorDrawer(DrawTrajectoryDrawEditorFn fn);
bool HasTrajectoryDrawEditor();
void DrawTrajectoryDrawEditor(bool* parOpen, float parMenuBarHeight);
} // namespace ImGUITools
} // namespace ECSEngine
