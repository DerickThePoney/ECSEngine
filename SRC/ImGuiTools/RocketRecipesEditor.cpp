#include "stdafx.h"

#include "RocketRecipesEditor.h"

namespace ECSEngine
{
namespace ImGUITools
{
namespace
{
DrawRocketRecipesEditorFn GDrawRocketRecipesEditor = nullptr;
}

void SetRocketRecipesEditorDrawer(DrawRocketRecipesEditorFn fn)
{
    GDrawRocketRecipesEditor = fn;
}

bool HasRocketRecipesEditor()
{
    return GDrawRocketRecipesEditor != nullptr;
}

void DrawRocketRecipesEditor(bool* parOpen, float parMenuBarHeight)
{
    if (GDrawRocketRecipesEditor != nullptr)
        GDrawRocketRecipesEditor(parOpen, parMenuBarHeight);
}
} // namespace ImGUITools
} // namespace ECSEngine
