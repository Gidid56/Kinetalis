#pragma once
#include "viewer/core.h"
#include <algorithm>
#include <cstddef>
#include <cmath>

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

    // Reserve a common left label column and use the remaining width for inputs.
    // At narrow widths the label moves above the input instead of clipping.
    inline void labeled_input(char const* label, float label_width)
    {
        const auto available = GetContentRegionAvail().x;
        const auto start = GetCursorPosX();
        AlignTextToFramePadding();
        TextUnformatted(label);
        if (available >= label_width + GetStyle().ItemSpacing.x + 4 * GetFontSize())
            SameLine(start + label_width + GetStyle().ItemSpacing.x);
        SetNextItemWidth(std::max(1.f, GetContentRegionAvail().x));
    }

    // Snap ordinary mouse movement near a preferred value. Ctrl-click and
    // keyboard input retain normal ImGui precision and bypass snapping.
    inline bool snap_slider_float(char const* id, float& value, float minimum,
        float maximum, float preferred, char const* format = "%.3f")
    {
        const auto old = value;
        const bool changed = SliderFloat(id, &value, minimum, maximum, format,
            ImGuiSliderFlags_NoRoundToFormat);
        if (changed and IsItemActive() and IsMouseDown(ImGuiMouseButton_Left) and
            not GetIO().KeyCtrl and std::abs(value - preferred) <= .01f * (maximum - minimum))
            value = preferred;

        if (IsItemHovered())
            SetTooltip("Default: %.4g\nRight-click to reset. Ctrl-click to enter a value.", preferred);
        if (BeginPopupContextItem())
        {
            if (MenuItem("Reset to default")) value = preferred;
            EndPopup();
        }
        return value != old;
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
