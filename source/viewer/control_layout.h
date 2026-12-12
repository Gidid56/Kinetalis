#pragma once
#include "viewer/core.h"

namespace viewer::ui
{
    using namespace ImGui;
    // Keep neighboring controls on one row only when the next item fits.
    inline void same_line_if_fits(char const* label, bool framed = true)
    {
        const auto item_width{ CalcTextSize(label).x + (framed
            ? GetFrameHeight() + GetStyle().ItemInnerSpacing.x
            : 2 * GetStyle().FramePadding.x) };
        if (GetContentRegionAvail().x - (GetItemRectMax().x - GetCursorScreenPos().x)
            >= GetStyle().ItemSpacing.x + item_width)
            SameLine();
    }
}
