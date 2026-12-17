#include "stdafx.h"

#include "TrajectoryDrawEditor.h"

namespace ECSEngine
{
namespace ImGUITools
{
namespace
{
DrawTrajectoryDrawEditorFn GDrawTrajectoryDrawEditor = nullptr;
}

void SetTrajectoryDrawEditorDrawer(DrawTrajectoryDrawEditorFn fn)
{
    GDrawTrajectoryDrawEditor = fn;
}

bool HasTrajectoryDrawEditor()
{
    return GDrawTrajectoryDrawEditor != nullptr;
}

void DrawTrajectoryDrawEditor(bool* parOpen, float parMenuBarHeight)
{
    if (GDrawTrajectoryDrawEditor != nullptr)
        GDrawTrajectoryDrawEditor(parOpen, parMenuBarHeight);
}
} // namespace ImGUITools
} // namespace ECSEngine
