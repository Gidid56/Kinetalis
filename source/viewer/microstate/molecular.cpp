#include "molecular.h"
#include "viewer/property_table.h"
#include "utility/file.h"

#include <algorithm>
#include <array>
#include <exception>
#include <filesystem>
#include <format>
#ifdef _WIN32
#include "viewer/dialog/windows.h"
#endif

using namespace viewer;
using namespace viewer::molecular;
using namespace physics::unit::literals;

namespace
{
    Color4 species_color(SpeciesId id)
    {
        constexpr std::array palette{
            utility::color::steelBlue, utility::color::tomato, utility::color::mediumSeaGreen,
            utility::color::gold, utility::color::mediumOrchid, utility::color::turquoise,
            utility::color::orange, utility::color::lightPink, utility::color::slateBlue,
            utility::color::yellowGreen, utility::color::lightSalmon, utility::color::lightBlue};
        if (id == microstate::molecule::vacant)
            return Color4{to_magnum(utility::color::gray), 1.f};
        return Color4{to_magnum(palette[(id - 1) % palette.size()]), 1.f};
    }

}

View::View(Microstate const& state)
    : live_{state}, definitions_{state.shared_species()}, states_{state.size()},
      displayed_(state.size()), spheres_{state.size()},
      controls_{state.geometry()}, diameter_{controls_.spacing()}
{
    for (auto site : state.sites()) publish(site.index(), site.species());
    synchronize(Task::pause);
}

void View::update(std::size_t index)
{
    const auto id{displayed_[index]};
    const auto object{static_cast<ObjectId>(index + 1)};
    auto color{species_color(id)};
    if (object == selected_)
        for (std::size_t component{}; component < 3; ++component)
            color[component] = std::min(1.f, 1.5f * color[component] + .15f);

    const auto radius{id == microstate::molecule::vacant
        ? (show_vacant_ ? .10f * controls_.spacing() : 0.f)
        : .5f * controls_.spacing()};
    spheres_.set(index, {to_magnum(geometry().position(static_cast<lattice::Index>(index))),
        radius, color, object});
}

void View::update_all()
{
    for (std::size_t i{}; i < displayed_.size(); ++i) update(i);
}

void View::synchronize(Task)
{
    states_.consume([this](std::size_t index, SpeciesId id) {
        displayed_[index] = id;
        update(index);
    });
}

void View::draw(Camera3D& camera, bool picking)
{
    spheres_.draw(camera, picking, diameter_ / controls_.spacing(), controls_.slice());
}

void View::set_selection(ObjectId id)
{
    const auto old{selected_};
    selected_ = id;
    if (old) update(old - 1);
    if (selected_ and selected_ != old) update(selected_ - 1);
}

void View::select(ObjectId id)
{
    if (id and id <= displayed_.size()) set_selection(id);
}

void View::clear_selection() { set_selection(0); }

void View::show_controls()
{
    controls_.show(diameter_, controls_.spacing());

    if (ImGui::TreeNode("Species colors"))
    {
        std::size_t id{};
        for (auto const& species : definitions_->definitions())
        {
            ++id;
            const auto color{species_color(static_cast<SpeciesId>(id))};
            ImGui::TextColored(ImVec4{color[0], color[1], color[2], 1.f}, "%s",
                species.formula().c_str());
            ImGui::SameLine();
            ImGui::TextWrapped("%s", species.name().c_str());
        }
        ImGui::TreePop();
    }
}

std::vector<PhysicalView::VisibilityControl> View::visibility_controls()
{
    return {{"Vacant sites", &show_vacant_, [this] { update_all(); }}};
}

void View::show_inspection()
{
    if (not ImGui::CollapsingHeader("Inspection", ImGuiTreeNodeFlags_DefaultOpen)) return;
    if (not selected_)
    {
        ImGui::TextWrapped("Double-click a molecule to inspect its adsorption site.");
        return;
    }
    const auto index{static_cast<lattice::Index>(selected_ - 1)};
    const auto id{displayed_[index]};
    const auto position{geometry().position(index)};
    if (ui::begin_properties("Molecular properties"))
    {
#ifndef NDEBUG
        ui::property_row("Site index", std::format("{}", index));
#endif
        ui::property_row("Position", std::format("x: {:nm;.5g}\ny: {:nm;.5g}\nz: {:nm;.5g}",
            position.x(), position.y(), position.z()));
        if (id == microstate::molecule::vacant)
            ui::property_row("Species", "Vacant");
        else
        {
            auto const& species{definitions_->definition(id)};
            ui::property_row("Species", species.name());
            ui::property_row("Formula", species.formula());
            ui::property_row("Atoms", std::format("{}", species.sites().size()));
            ui::property_row("Bonds", std::format("{}", species.bonds().size()));
            ui::property_row("Charge / e", std::format("{}", species.charge()));
#ifndef NDEBUG
            ui::property_row("Species ID", std::format("{}", id));
#endif
        }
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
            auto selected = dialog::show_save_file_dialog_windows(L"Export molecules", L"microstate", L"xyz", filters, 1);
            const auto path = selected ? std::filesystem::path{*selected} : std::filesystem::path{};
#else
            const std::filesystem::path path{"microstate"};
#endif
            if (not path.empty())
            {
                utility::file::write<utility::file::Type::xyz>(path, live_.to_xyz_file());
                export_error_.clear();
            }
        }
        catch (std::exception const& e) { export_error_ = e.what(); }
    }
    ImGui::EndDisabled();
    if (not export_error_.empty()) ImGui::TextWrapped("%s", export_error_.c_str());
}
