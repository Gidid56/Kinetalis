#pragma once
#include "viewer/core.h"
#include <algorithm>
#include <cstddef>

namespace viewer::ui
{
    using namespace ImGui;
    inline float control_width(char const* label, bool selection = true)
    {
        return CalcTextSize(label).x + (selection
            ? GetFrameHeight() + GetStyle().ItemInnerSpacing.x
            : 2 * GetStyle().FramePadding.x);
    }

    // Center each row of a control group, wrapping at the available width.
    template <class Width_, class Draw_>
    void centered_controls(std::size_t count, Width_ width, Draw_ draw)
    {
        const auto available = GetContentRegionAvail().x;
        const auto spacing = GetStyle().ItemSpacing.x;
        for (std::size_t first{}; first < count;)
        {
            auto last = first + 1;
            auto row_width = width(first);
            while (last < count)
            {
                const auto next = width(last);
                if (row_width + spacing + next > available) break;
                row_width += spacing + next;
                ++last;
            }
            SetCursorPosX(GetCursorPosX() + std::max(0.0f, (available - row_width) / 2));
            for (auto i = first; i < last; ++i)
            {
                if (i != first) SameLine();
                draw(i);
            }
            first = last;
        }
    }

    // Keep neighboring controls on one row only when the next item fits.
    inline void same_line_if_fits(char const* label, bool framed = true)
    {
        const auto item_width = control_width(label, framed);
        if (GetContentRegionAvail().x - (GetItemRectMax().x - GetCursorScreenPos().x)
            >= GetStyle().ItemSpacing.x + item_width)
            SameLine();
    }
}
