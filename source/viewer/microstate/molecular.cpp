#include "molecular.h"
#include "viewer/property_table.h"
#include "utility/file.h"

#include <algorithm>
#include <array>
#include <exception>
#include <filesystem>
#include <format>
#include <limits>
#include <stdexcept>
#ifdef _WIN32
#include "viewer/dialog/windows.h"
#endif

using namespace viewer;
using namespace viewer::molecular;
using namespace physics::unit::literals;

namespace
{
    std::size_t slots_per_site(Microstate::SpeciesTable const& table)
    {
        std::size_t result{1};
        for (auto const& species : table.definitions())
            result = std::max(result, species.sites().size());
        return result;
    }

    std::size_t sphere_count(std::size_t sites, std::size_t slots)
    {
        const auto limit{static_cast<std::size_t>(std::numeric_limits<Magnum::Int>::max())};
        if (sites > limit / slots)
            throw std::length_error{"Too many molecular atom slots for one GPU mesh."};
        return sites * slots;
    }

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

    bool same_slice(rendering::Slice const& a, rendering::Slice const& b)
    {
        return a.axis == b.axis and a.minimum == b.minimum and a.maximum == b.maximum;
    }
}

View::View(Microstate const& state)
    : live_{state}, definitions_{state.shared_species()}, states_{state.size()},
      displayed_(state.size()), slots_per_site_{slots_per_site(*definitions_)},
      spheres_{sphere_count(state.size(), slots_per_site_)},
      controls_{state.geometry()}, atom_size_{controls_.spacing()}, species_size_{controls_.spacing()}
{
    for (auto site : state.sites()) publish(site.index(), site.species());
    synchronize(Task::pause);
}

bool View::visible(Vector3 const& anchor) const noexcept
{
    return not slice_.enabled() or
        (anchor[slice_.axis] >= slice_.minimum and anchor[slice_.axis] <= slice_.maximum);
}

void View::update(std::size_t index)
{
    const auto anchor{to_magnum(geometry().position(static_cast<lattice::Index>(index)))};
    const auto id{displayed_[index]};
    const auto object{static_cast<ObjectId>(index + 1)};
    const auto highlight = [&](Color4 color) {
        if (object == selected_)
            for (std::size_t component{}; component < 3; ++component)
                color[component] = std::min(1.f, 1.5f * color[component] + .15f);
        return color;
    };

    const auto first{index * slots_per_site_};
    std::size_t used{};
    if (visible(anchor))
    {
        if (id == microstate::molecule::vacant)
        {
            if (show_vacant_)
                spheres_.set(first + used++, {anchor, .10f * controls_.spacing(),
                    highlight(species_color(id)), object});
        }
        else if (mode_ == ViewMode::species)
        {
            spheres_.set(first + used++, {anchor, .5f * species_size_,
                highlight(species_color(id)), object});
        }
        else
        {
            const auto scale{atom_size_ / controls_.spacing() *
                (mode_ == ViewMode::ball_and_stick ? .25f : 1.f)};
            for (auto const& site : definitions_->definition(id).sites())
            {
                const auto radius{static_cast<float>((site.atom.display_radius() / 1_nm).value()) * scale};
                const Color4 color{to_magnum(chemistry::element::color(site.atom.element)), 1.f};
                spheres_.set(first + used++, {anchor + to_magnum(site.position), radius,
                    highlight(color), object});
            }
        }
    }

    // A smaller or vacant species must clear all formerly occupied slots.
    for (; used < slots_per_site_; ++used)
        spheres_.set(first + used, {});
}

void View::update_all()
{
    for (std::size_t i{}; i < displayed_.size(); ++i) update(i);
    bonds_dirty_ = true;
}

void View::update_bonds()
{
    if (mode_ != ViewMode::ball_and_stick) return;
    std::vector<rendering::Line> lines;
    const Color4 color{to_magnum(utility::color::lightGray), 1.f};
    constexpr auto max_lines{static_cast<std::size_t>(std::numeric_limits<Magnum::Int>::max()) / 2};
    for (std::size_t i{}; i < displayed_.size(); ++i)
    {
        const auto id{displayed_[i]};
        if (id == microstate::molecule::vacant) continue;
        const auto anchor{to_magnum(geometry().position(static_cast<lattice::Index>(i)))};
        if (not visible(anchor)) continue;
        auto const& definition{definitions_->definition(id)};
        const auto atoms{definition.sites()};
        if (definition.bonds().size() > max_lines - lines.size())
            throw std::length_error{"Too many molecular bonds for one GPU mesh."};
        for (auto const& bond : definition.bonds())
            lines.push_back({anchor + to_magnum(atoms[bond.first].position),
                anchor + to_magnum(atoms[bond.second].position), color});
    }
    bonds_.set(lines);
    bonds_dirty_ = false;
}

void View::synchronize(Task)
{
    if (states_.consume([this](std::size_t index, SpeciesId id) {
        displayed_[index] = id;
        update(index);
    }))
        bonds_dirty_ = true;
}

void View::draw(Camera3D& camera, bool picking)
{
    // Slabs are applied to molecular anchors during expansion, so all atoms
    // and bonds of a selected molecule remain visible together.
    if (not picking and mode_ == ViewMode::ball_and_stick)
    {
        if (bonds_dirty_) update_bonds();
        bonds_.draw(camera);
    }
    spheres_.draw(camera, picking);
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
    const auto old_mode{mode_};
    const auto old_vacant{show_vacant_};
    const auto old_atom_size{atom_size_};
    const auto old_species_size{species_size_};
    constexpr char const* modes[]{"Ball and stick", "Space filling", "Species"};
    int mode{static_cast<int>(mode_)};
    ui::labeled_input("Mode", ui::SiteControls::label_width());
    if (ImGui::Combo("##molecular_mode", &mode, modes, 3))
        mode_ = static_cast<ViewMode>(mode);

    ImGui::Checkbox("Vacant sites", &show_vacant_);
    if (mode_ == ViewMode::species)
        controls_.show(species_size_, controls_.spacing());
    else
        controls_.show(atom_size_, controls_.spacing());

    const auto slice{controls_.slice()};
    if (mode_ != old_mode or show_vacant_ != old_vacant or
        atom_size_ != old_atom_size or species_size_ != old_species_size or
        not same_slice(slice_, slice))
    {
        slice_ = slice;
        update_all();
    }

    if (mode_ == ViewMode::species and ImGui::TreeNode("Species colors"))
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
