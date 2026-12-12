#pragma once
#include "viewer/core.h"
#include <algorithm>
#include <string_view>
#include "number_format.h"

namespace viewer::ui
{
    using namespace ImGui;
    inline constexpr auto table{ ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp };

    inline float property_label_width()
    {
        return std::max({ CalcTextSize("Rejection fraction").x,
                          CalcTextSize("Representation").x,
                          CalcTextSize("Bravais lattice").x,
                          CalcTextSize("Accepted steps").x });
    }

    inline float property_value_width()
    {
        // Reserve room for typical single-line values rather than matching label width.
        return std::max({ CalcTextSize("1.2345e+08 s").x,
                          CalcTextSize("4,294,967,294").x,
                          CalcTextSize("x: -123.456 nm").x,
                          CalcTextSize("9999 ns/step").x,
                          CalcTextSize("Representation").x });
    }

    inline constexpr float property_value_scale{1.03f};

    inline bool begin_properties(char const* id, bool proportional = false)
    {
        const auto available{ GetContentRegionAvail().x };
        if (not BeginTable(id, 2, table))
            return false;

        if (proportional)
        {
            // Keep the main table's nominal proportions, scaling both columns.
            TableSetupColumn("Property", ImGuiTableColumnFlags_WidthStretch, property_label_width());
            TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch,
                property_value_scale * property_value_width());
        }
        else
        {
            const auto label_width{ std::min(property_label_width(), 0.60f * available) };
            TableSetupColumn("Property", ImGuiTableColumnFlags_WidthFixed, label_width);
            TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
        }
        return true;
    }

    inline void cell_text(std::string_view value)
    {
        PushTextWrapPos(GetCursorPosX() + std::max(1.0f, GetContentRegionAvail().x));
        TextUnformatted(value.data(), value.data() + value.size());
        PopTextWrapPos();
    }

    inline void property_row(std::string_view label, std::string_view value)
    {
        TableNextRow();
        TableSetColumnIndex(0);
        cell_text(label);
        TableSetColumnIndex(1);
        cell_text(group_number(value));
    }
}
