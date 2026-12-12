#include "plots.h"
#include "viewer/core.h"
#include <cmath>
#include <limits>
#include <array>
#include <format>
#include <string_view>

namespace viewer
{
    namespace
    {
        struct Unit { std::string_view name; double factor; };
        std::vector<Unit> units(std::string_view unit)
        {
            if (unit == "s") return {{"s",1}, {"ms",1e3}, {"us",1e6}, {"min",1./60}, {"h",1./3600}};
            if (unit == "nm") return {{"nm",1}, {"pm",1e3}, {"um",1e-3}, {"m",1e-9}};
            if (unit == "A") return {{"A",1}, {"mA",1e3}, {"uA",1e6}, {"nA",1e9}, {"pA",1e12}};
            if (unit == "Hz") return {{"Hz",1}, {"kHz",1e-3}, {"MHz",1e-6}};
            if (unit == "eV") return {{"eV",1}, {"meV",1e3}, {"J",1.602176634e-19}};
            return {{unit, 1}};
        }

        void unit_select(char const* label, std::vector<Unit> const& available, int& index)
        {
            if (index < 0 or static_cast<std::size_t>(index) >= available.size()) index = 0;
            if (available.size() <= 1) return;
            ImGui::SetNextItemWidth(90);
            if (ImGui::BeginCombo(label, std::string{available[index].name}.c_str()))
            {
                for (std::size_t i{}; i < available.size(); ++i)
                    if (ImGui::Selectable(std::string{available[i].name}.c_str(), index == static_cast<int>(i)))
                        index = static_cast<int>(i);
                ImGui::EndCombo();
            }
        }

        constexpr std::array axis_names{"Accepted steps", "Attempts", "Physical time", "Sweeps", "Runtime"};
        bool axis_available(Progress const& progress, Coordinate axis)
        {
            return coordinate(progress.coordinates, axis).has_value();
        }
        std::string label_with_unit(std::string_view label, std::string_view unit)
        {
            return unit.empty() ? std::string{label} : std::format("{} ({})", label, unit);
        }
        double plot_value(double value, double factor, bool logarithmic)
        {
            value *= factor;
            if (not std::isfinite(value) or (logarithmic and value <= 0))
                return std::numeric_limits<double>::quiet_NaN();
            return value;
        }

        void draw_panel(ScientificHistory::Panel& panel, Progress const& progress)
        {
            auto const& descriptor = panel.descriptor;
            const bool historical = descriptor.kind == simulation::ObservableKind::history;
            if (historical)
            {
                const auto selected = static_cast<int>(panel.axis);
                ImGui::SetNextItemWidth(155);
                if (ImGui::BeginCombo("X coordinate", axis_names[selected]))
                {
                    for (std::size_t i{}; i < axis_names.size(); ++i)
                    {
                        const auto axis = static_cast<Coordinate>(i);
                        if (axis_available(progress, axis) and ImGui::Selectable(axis_names[i], i == static_cast<std::size_t>(selected)))
                        {
                            panel.axis = axis;
                            panel.x_unit = 0;
                        }
                    }
                    ImGui::EndCombo();
                }
            }
            ImGui::Checkbox("Log X", &panel.log_x);
            ImGui::SameLine();
            ImGui::Checkbox("Log Y", &panel.log_y);

            auto x_name = historical ? std::string{axis_names[static_cast<int>(panel.axis)]} : descriptor.x_label;
            auto x_units = units(historical ? (panel.axis == Coordinate::runtime or
                panel.axis == Coordinate::physical_time ? "s" : "") : descriptor.x_unit);
            auto y_units = units(descriptor.y_unit);
            unit_select("X unit", x_units, panel.x_unit);
            unit_select("Y unit", y_units, panel.y_unit);
            auto const& xu = x_units[panel.x_unit];
            auto const& yu = y_units[panel.y_unit];
            auto x_label = label_with_unit(x_name, xu.name);
            auto y_label = label_with_unit(descriptor.y_label, yu.name);

            if (ImPlot::BeginPlot("##plot", ImVec2{-1, 220}, ImPlotFlags_NoTitle))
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
                            std::optional<double>{curve.x[i]};
                        const auto px = plot_value(raw_x.value_or(std::numeric_limits<double>::quiet_NaN()), xu.factor, panel.log_x);
                        const auto py = plot_value(curve.y[i], yu.factor, panel.log_y);
                        if (descriptor.kind == simulation::ObservableKind::distribution)
                        {
                            if (not std::isfinite(px) or not std::isfinite(py)) continue;
                            x.push_back(px + offset);
                        }
                        else x.push_back(px);
                        y.push_back(py);
                    }
                    if (not y.empty())
                    {
                        const auto count = static_cast<int>(y.size());
                        if (descriptor.kind == simulation::ObservableKind::distribution)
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

        if (ImGui::TreeNode("Available plots"))
        {
            for (auto const& key : history.order)
            {
                auto& panel = history.panels.at(key);
                ImGui::PushID(static_cast<int>(key.first));
                ImGui::Checkbox(key.second.c_str(), &panel.visible);
                ImGui::PopID();
            }
            ImGui::TreePop();
        }

        std::optional<std::pair<std::size_t, std::size_t>> reorder;
        for (std::size_t i{}; i < history.order.size(); ++i)
        {
            auto const& key = history.order[i];
            auto& panel = history.panels.at(key);
            if (not panel.visible) continue;
            ImGui::PushID(static_cast<int>(key.first));
            ImGui::PushID(key.second.c_str());
            if (ImGui::CollapsingHeader(key.second.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
            {
                ImGui::BeginDisabled(i == 0);
                if (ImGui::SmallButton("Up") and i) reorder = std::pair{i, i-1};
                ImGui::EndDisabled();
                ImGui::SameLine();
                ImGui::BeginDisabled(i + 1 == history.order.size());
                if (ImGui::SmallButton("Down") and i + 1 < history.order.size()) reorder = std::pair{i, i+1};
                ImGui::EndDisabled();
                draw_panel(panel, history.progress);
            }
            ImGui::PopID();
            ImGui::PopID();
        }
        if (reorder) std::swap(history.order[reorder->first], history.order[reorder->second]);
    }
}
