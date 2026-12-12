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
    : geometry_{geometry}, read_{std::move(read)}, export_{std::move(save)},
      states_{geometry.size()}, glyphs_{positions(geometry)}
{
    spacing_ = static_cast<float>((geometry.unit_cell().nearest_neighbor_distance() / 1_nm).value());
    if (not std::isfinite(spacing_) or spacing_ <= 0.f) spacing_ = .3f / .85f;
    default_length_ = .85f * spacing_;
    style_.length = default_length_;
    style_.color = planar ? rendering::OrientationColor::azimuth : rendering::OrientationColor::projection;

    if (geometry.size()) minimum_ = maximum_ = to_magnum(geometry.position(0));
    for (std::size_t i{}; i < geometry.size(); ++i)
    {
        const auto index{static_cast<lattice::Index>(i)};
        const auto position = to_magnum(geometry.position(index));
        for (std::size_t axis{}; axis < 3; ++axis)
        {
            minimum_[axis] = std::min(minimum_[axis], position[axis]);
            maximum_[axis] = std::max(maximum_[axis], position[axis]);
        }
        states_.publish(i, rendering::pack_orientation(read_(index)));
    }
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
    const auto axis = static_cast<std::size_t>(style_.slice_axis);
    const auto extent = maximum_[axis] - minimum_[axis];
    const auto center = minimum_[axis] + slice_center_ * extent;
    const auto half_width = .5f * slice_width_ * extent;
    style_.slice_min = center - half_width;
    style_.slice_max = center + half_width;
    glyphs_.draw(camera, style_, picking);
}

void View::select(ObjectId id)
{
    if (id and id <= states_.size()) style_.selected = id;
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

    const auto label_width = std::max({ImGui::CalcTextSize("Color").x,
        ImGui::CalcTextSize("Size / nm").x, ImGui::CalcTextSize("Center").x,
        ImGui::CalcTextSize("Width").x});
    constexpr char const* colors[]{"Projection", "Azimuth", "Cartesian"};
    constexpr char const* axes[]{"X", "Y", "Z"};
    int color = static_cast<int>(style_.color);
    ui::labeled_input("Color", label_width);
    const auto available = ImGui::GetContentRegionAvail().x;
    const auto axis_width = ImGui::CalcTextSize("Z").x + ImGui::GetFrameHeight()
        + 2 * ImGui::GetStyle().FramePadding.x;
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

    ui::labeled_input("Size / nm", label_width);
    ui::snap_slider_float("##size", style_.length, .05f * spacing_, 2.f * spacing_, default_length_);

    const auto slice_start = ImGui::GetCursorPosX();
    const auto slice_available = ImGui::GetContentRegionAvail().x;
    ImGui::Checkbox("Slice", &style_.slice);
    if (slice_available >= ui::control_width("Slice") + spacing + axis_width)
        ImGui::SameLine(slice_start + slice_available - axis_width);
    ImGui::SetNextItemWidth(axis_width);
    ImGui::Combo("##slice_axis", &style_.slice_axis, axes, 3);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Slice axis");

    if (style_.slice)
    {
        ui::labeled_input("Center", label_width);
        ui::snap_slider_float("##slice_center", slice_center_, 0.f, 1.f, default_center, "%.2f");
        ui::labeled_input("Width", label_width);
        ui::snap_slider_float("##slice_width", slice_width_, .001f, 1.f, default_width);
    }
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
            const auto path = selected ? std::filesystem::path{*selected} : std::filesystem::path{};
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
