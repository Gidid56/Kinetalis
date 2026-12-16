#pragma once
#include "viewer/core.h"
#include "chemistry/element.h"
#include <array>
#include <cstddef>
#include <utility>

namespace viewer::ui
{
    // Track the elements available to the view, without scanning sites per frame.
    using ElementColors = std::array<bool, static_cast<std::size_t>(chemistry::Element::Og) + 1>;

    inline void add_element(ElementColors& elements, chemistry::Element element) noexcept
    {
        if (chemistry::element::is_valid(element))
            elements[std::to_underlying(element)] = true;
    }

    inline void show_element_colors(ElementColors const& elements)
    {
        if (not ImGui::TreeNode("Element colors")) return;
        for (std::size_t i{1}; i < elements.size(); ++i)
        {
            if (not elements[i]) continue;
            const auto element{static_cast<chemistry::Element>(i)};
            const auto color{to_magnum(chemistry::element::color(element))};
            const auto symbol{chemistry::element::symbol(element)};
            const auto name{chemistry::element::name(element)};
            ImGui::TextColored(ImVec4{color[0], color[1], color[2], 1.f},
                "%.*s", static_cast<int>(symbol.size()), symbol.data());
            ImGui::SameLine();
            ImGui::TextWrapped("%.*s", static_cast<int>(name.size()), name.data());
        }
        ImGui::TreePop();
    }
}
