#include "plots.h"
#include "viewer/core.h"
#include "viewer/control_layout.h"
#include <cmath>
#include <limits>
#include <array>
#include <format>
#include <string_view>

namespace viewer
{
    namespace
    {
        constexpr std::array axis_names{"Accepted steps", "Attempts", "Physical time", "Sweeps", "Runtime"};
        bool axis_available(Progress const& progress, Coordinate axis)
        {
            return coordinate(progress.coordinates, axis).has_value();
        }
        std::string label_with_unit(std::string_view label, std::string_view unit)
        {
            return unit.empty() ? std::string{label} : std::format("{} ({})", label, unit);
        }
        double plot_value(double value, bool logarithmic)
        {
            if (not std::isfinite(value) or (logarithmic and value <= 0))
                return std::numeric_limits<double>::quiet_NaN();
            return value;
        }

        void draw_panel(ScientificHistory::Panel& panel, Progress const& progress)
        {
            auto const& descriptor = panel.descriptor;
            const bool historical = descriptor.kind == simulation::observable::Kind::history;
            ImGui::Checkbox("Log X", &panel.log_x);
            ui::same_line_if_fits("Log Y");
            ImGui::Checkbox("Log Y", &panel.log_y);
            if (historical)
            {
                const auto selected = static_cast<int>(panel.axis);
                const auto combo_width = 10.0f * ImGui::GetFontSize();
                const auto required_width = combo_width + ImGui::GetStyle().ItemInnerSpacing.x
                    + ImGui::CalcTextSize("X coordinate").x;
                const auto remaining_width = ImGui::GetContentRegionAvail().x
                    - (ImGui::GetItemRectMax().x - ImGui::GetCursorScreenPos().x);
                if (remaining_width >= ImGui::GetStyle().ItemSpacing.x + required_width)
                    ImGui::SameLine();
                ImGui::SetNextItemWidth(combo_width);
                if (ImGui::BeginCombo("X coordinate", axis_names[selected]))
                {
                    for (std::size_t i{}; i < axis_names.size(); ++i)
                    {
                        const auto axis = static_cast<Coordinate>(i);
                        if (axis_available(progress, axis) and ImGui::Selectable(axis_names[i], i == static_cast<std::size_t>(selected)))
                        {
                            panel.axis = axis;
                        }
                    }
                    ImGui::EndCombo();
                }
            }

            auto x_name = historical ? std::string{ axis_names[static_cast<int>(panel.axis)] } : descriptor.x_label;
            const std::string_view x_unit = historical
                ? (panel.axis == Coordinate::runtime or panel.axis == Coordinate::physical_time ? "s" : "")
                : std::string_view{ descriptor.x_unit };
            auto x_label = label_with_unit(x_name, x_unit);
            auto y_label = label_with_unit(descriptor.y_label, descriptor.y_unit);

            if (ImPlot::BeginPlot("##plot", ImVec2{-1, 308}, ImPlotFlags_NoTitle))
            {
                ImPlot::SetupAxis(ImAxis_X1, x_label.c_str(), ImPlotAxisFlags_AutoFit);
                ImPlot::SetupAxis(ImAxis_Y1, y_label.c_str(), ImPlotAxisFlags_AutoFit);
                ImPlot::SetupAxisScale(ImAxis_X1, panel.log_x ? ImPlotScale_Log10 : ImPlotScale_Linear);
                ImPlot::SetupAxisScale(ImAxis_Y1, panel.log_y ? ImPlotScale_Log10 : ImPlotScale_Linear);
                ImPlot::SetupLegend(ImPlotLocation_NorthWest);
                const auto width = 0.8 / std::max<std::size_t>(1, panel.curves.size());
                auto offset = -0.4 + width / 2;
                for (auto const& [name, curve] : panel.curves)
                {
                    std::vector<double> x, y;
                    x.reserve(curve.y.size());
                    y.reserve(curve.y.size());
                    for (std::size_t i{}; i < curve.y.size(); ++i)
                    {
                        const auto raw_x = historical ? coordinate(curve.coordinates[i], panel.axis) :
                            std::optional<double>{ curve.x[i] };
                        const auto px = plot_value(raw_x.value_or(std::numeric_limits<double>::quiet_NaN()), panel.log_x);
                        const auto py = plot_value(curve.y[i], panel.log_y);
                        if (descriptor.kind == simulation::observable::Kind::distribution)
                        {
                            if (not std::isfinite(px) or not std::isfinite(py))
                                continue;
                            x.push_back(px + offset);
                        }
                        else x.push_back(px);
                        y.push_back(py);
                    }
                    if (not y.empty())
                    {
                        const auto count = static_cast<int>(y.size());
                        if (descriptor.kind == simulation::observable::Kind::distribution)
                            ImPlot::PlotBars(name.c_str(), x.data(), y.data(), count, width);
                        else
                            ImPlot::PlotLine(name.c_str(), x.data(), y.data(), count);
                    }
                    offset += width;
                }
                ImPlot::EndPlot();
            }
            if (panel.decimated)
                ImGui::TextDisabled("%zu plotted points decimated", panel.decimated);
        }
    }

    void draw_plots(ScientificHistory& history)
    {
        if (history.dropped)
            ImGui::TextWrapped("Viewer queue omitted %zu samples; scientific file output is unaffected.", history.dropped);

        for (auto const& key : history.order)
        {
            auto& panel = history.panels.at(key);
            ImGui::PushID(static_cast<int>(key.first));
            ImGui::PushID(key.second.c_str());
            if (ImGui::CollapsingHeader(key.second.c_str()))
                draw_panel(panel, history.progress);
            ImGui::PopID();
            ImGui::PopID();
        }
    }
}
