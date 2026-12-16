#include "spin.h"
#include "viewer/property_table.h"
#include "viewer/control_layout.h"
#include "utility/file.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <utility>
#include <vector>
#ifdef _WIN32
#include "viewer/dialog/windows.h"
#endif

using namespace viewer;
using namespace viewer::spin;
using namespace physics::unit::literals;

namespace
{
    std::vector<Vector3> positions(Geometry const& geometry)
    {
        std::vector<Vector3> result;
        result.reserve(geometry.size());
        for (auto const& position : geometry.positions())
            result.push_back(to_magnum(position));
        return result;
    }
}

View::View(Geometry const& geometry, Read read, Export save, bool planar)
    : geometry_{ geometry }, read_{ std::move(read) }, export_{ std::move(save) },
      states_{ geometry.size() }, glyphs_{ positions(geometry) }, controls_{ geometry },
      arrow_length_{ .85f * controls_.spacing() }, sphere_diameter_{ controls_.spacing() }
{
    style_.color = planar ? rendering::OrientationColor::azimuth : rendering::OrientationColor::projection;
    for (std::size_t i{}; i < geometry.size(); ++i)
        states_.publish(i, rendering::pack_orientation(read_(static_cast<lattice::Index>(i))));
    synchronize(Task::pause);
}

void View::synchronize(Task task)
{
    task_ = task;
    states_.consume([this](std::size_t index, rendering::Orientation value) {
        glyphs_.set(index, value);
    });
}

void View::draw(Camera3D& camera, bool picking)
{
    style_.length = style_.spheres ? sphere_diameter_ : arrow_length_;
    style_.slice = controls_.slice();
    glyphs_.draw(camera, style_, picking);
}

void View::select(ObjectId id)
{
    if (id and id <= states_.size())
        style_.selected = id;
}

void View::clear_selection() { style_.selected = 0; }

void View::show_controls()
{
    int mode = style_.spheres ? 1 : 0;
    constexpr char const* modes[]{"Arrows", "Spheres"};
    ui::centered_controls(std::size(modes),
        [&](auto i) { return ui::control_width(modes[i]); },
        [&](auto i) { ImGui::RadioButton(modes[i], &mode, static_cast<int>(i)); });
    style_.spheres = mode == 1;

    const auto label_width = ui::SiteControls::label_width();
    constexpr char const* colors[]{"Projection", "Azimuth", "Cartesian"};
    constexpr char const* axes[]{"X", "Y", "Z"};
    int color = static_cast<int>(style_.color);
    ui::labeled_input("Color", label_width);
    const auto available = ImGui::GetContentRegionAvail().x;
    const auto axis_width = ui::SiteControls::axis_width();
    const auto spacing = ImGui::GetStyle().ItemSpacing.x;
    // Keep room for the axis whenever projection is selected. If the panel
    // becomes too narrow for both dropdowns, place the axis on its own row.
    const bool projection = style_.color == rendering::OrientationColor::projection;
    const bool inline_axis = available >= axis_width + spacing + 6 * ImGui::GetFontSize();
    ImGui::SetNextItemWidth(projection and inline_axis ? available - axis_width - spacing : available);
    if (ImGui::Combo("##color", &color, colors, 3))
        style_.color = static_cast<rendering::OrientationColor>(color);
    if (style_.color == rendering::OrientationColor::projection)
    {
        if (projection and inline_axis)
        {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(axis_width);
        }
        else
            ui::labeled_input("Axis", label_width);
        ImGui::Combo("##projection_axis", &style_.projection_axis, axes, 3);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Projection axis");
    }

    if (style_.spheres)
        controls_.show(sphere_diameter_, controls_.spacing());
    else
        controls_.show(arrow_length_, .85f * controls_.spacing());
}

void View::show_inspection()
{
    if (not ImGui::CollapsingHeader("Inspection", ImGuiTreeNodeFlags_DefaultOpen)) return;
    if (not style_.selected or style_.selected > states_.size())
    {
        ImGui::TextWrapped("Double-click a spin to inspect.");
        return;
    }

    const auto index = static_cast<lattice::Index>(style_.selected - 1);
    // Only the render thread starts the worker. A paused controller state
    // guarantees that the worker no longer mutates the physical microstate.
    const auto exact = task_ == Task::pause;
    const auto vector = exact ? read_(index) : rendering::unpack_orientation(states_.state(index));
    const auto position = geometry().position(index);
    if (ui::begin_properties("Spin properties"))
    {
        ui::property_row("Site index", std::format("{}", index));
        ui::property_row("Position", std::format("x: {:nm;.5g}\ny: {:nm;.5g}\nz: {:nm;.5g}",
            position.x(), position.y(), position.z()));
        ui::property_row(exact ? "Spin" : "Displayed spin", std::format("x: {:.5g}\ny: {:.5g}\nz: {:.5g}",
            vector.x(), vector.y(), vector.z()));
        ImGui::EndTable();
    }
}

void View::show_export_controls(Task task)
{
    ImGui::Separator();
    ImGui::BeginDisabled(task != Task::pause);
    if (ImGui::Button("Export XYZ"))
    {
        try
        {
#ifdef _WIN32
            const COMDLG_FILTERSPEC filters[] = {{L"XYZ Files (*.xyz)", L"*.xyz"}};
            auto selected = dialog::show_save_file_dialog_windows(L"Export spins", L"microstate", L"xyz", filters, 1);
            const auto path = selected ? std::filesystem::path{ *selected } : std::filesystem::path{};
#else
            const std::filesystem::path path{"microstate"};
#endif
            if (not path.empty())
            {
                utility::file::write<utility::file::Type::xyz>(path, export_());
                export_error_.clear();
            }
        }
        catch (std::exception const& e) { export_error_ = e.what(); }
    }
    ImGui::EndDisabled();
    if (not export_error_.empty()) ImGui::TextWrapped("%s", export_error_.c_str());
}
