#include "atomic.h"
#include "atomic_replay.h"
#include "viewer/property_table.h"
#include "viewer/control_layout.h"
#include "utility/file.h"
#include "utility/enums.h"
#include <algorithm>
#include <format>
#include <array>
#ifdef _WIN32
#include "viewer/dialog/windows.h"
#endif

using namespace viewer;
using namespace viewer::atomic;
using namespace physics::unit::literals;

namespace utility::color
{
    constexpr std::array colors{
        white,
        red,
        green,
        blue,
        yellow,
        maroon,
        cyan,
        gray,
        teal,
        olive,
        navy,
        magenta,
        silver,
        lime,
        black,
        purple,
        darkBlue,
        firebrick,
        darkOrange,
        paleVioletRed,
        slateGray,
        hotPink,
        slateBlue,
        darkMagenta,
        darkTurquoise,
        ghostWhite,
        chocolate,
        lightBlue,
        mediumOrchid,
        blanchedAlmond,
        darkOrchid,
        deepPink,
        lightGoldenrodYellow,
        turquoise,
        thistle,
        lawnGreen,
        orangeRed,
        papayaWhip,
        aquamarine,
        darkSalmon,
        rosyBrown,
        mediumAquamarine,
        gold,
        moccasin,
        dimGray,
        lightCyan,
        lemonChiffon,
        mediumSlateBlue,
        salmon,
        cadetBlue,
        oldLace,
        limeGreen,
        steelBlue,
        peru,
        lightSlateGray,
        tomato,
        brown,
        plum,
        lightCoral,
        lightYellow,
        lightGreen,
        orange,
        mediumSeaGreen,
        blueViolet,
        indigo,
        cornsilk,
        oliveDrab,
        tan,
        azure,
        greenYellow,
        chartreuse,
        navajoWhite,
        darkViolet,
        khaki,
        indianRed,
        bisque,
        lightSkyBlue,
        linen,
        darkOliveGreen,
        sandyBrown,
        paleGreen,
        mediumVioletRed,
        cornflowerBlue,
        paleTurquoise,
        lightPink,
        darkSlateGray,
        lightSalmon,
        dodgerBlue,
        seaGreen,
        sienna,
        darkSlateBlue,
        lightGray,
        lightSteelBlue,
        royalBlue,
        lightSeaGreen,
        deepSkyBlue,
        mediumBlue,
        floralWhite,
        darkGray,
        darkKhaki,
        saddleBrown,
        lavenderBlush,
        darkGoldenrod,
        darkRed,
        aliceBlue,
        crimson,
        peachPuff,
        midnightBlue,
        violet,
        paleGoldenrod,
        seashell,
        springGreen,
        goldenrod,
        mediumPurple,
        mediumSpringGreen,
        powderBlue,
        coral,
        yellowGreen,
        skyBlue,
        gainsboro,
        snow,
        antiqueWhite,
        burlywood,
        forestGreen,
        mediumTurquoise,
        lavender,
        darkSeaGreen,
        beige,
        mistyRose,
        mintCream,
        whiteSmoke,
        darkGreen,
        orchid,
        honeydew,
        wheat,
        pink,
        darkCyan,
        ivory,
    };
}

constexpr auto scale(auto max) { return 4.f / max; };
constexpr auto ad(auto max) { return max * (1 / 4.f); };
constexpr auto kink(auto max) { return max * (2 / 4.f); };
constexpr auto surface(auto max) { return max * (3 / 4.f); };
constexpr auto bulk(auto max) { return max; };

constexpr auto red = [](Coordination coordination, auto max) -> Magnum::Color3::Type {
    if (coordination <= kink(max))
        return 1;
    if (coordination >= surface(max))
        return 0;
    return 1 - (coordination - kink(max)) * scale(max);
};

constexpr auto green = [](Coordination coordination, auto max) -> Magnum::Color3::Type {
    if (coordination <= ad(max))
        return 1;
    if (coordination <= kink(max))
        return 1 - (coordination - ad(max)) * scale(max);
    if (coordination <= surface(max))
        return (coordination - kink(max)) * scale(max);
    return 1 - (coordination - surface(max)) * scale(max);
};

constexpr auto blue = [](Coordination coordination, auto max) -> Magnum::Color3::Type {
    if (coordination <= ad(max))
        return 1 - coordination * scale(max);
    if (coordination <= surface(max))
        return 0;
    return (coordination - surface(max)) * scale(max);
};

Magnum::Color3 color_neighbors(Coordination coordination, auto max)
{
    if (max == 0)
        return { 1.0f, 1.0f, 1.0f };
    return { red(coordination, max), green(coordination, max), blue(coordination, max) };
}

Magnum::Color3 color_element(chemistry::Element element) { return to_magnum(color(element)); }

Magnum::Color3 color_id(std::uint64_t id)
{
    using utility::color::colors;
    return to_magnum(colors.at(id % std::size(colors)));
}


namespace
{
    Color4 site_color(State state, ViewMode mode, lattice::Index index, std::size_t max_neighbors)
    {
        if (mode == ViewMode::elements)
            return Color4{ color_element(state.element), 1.f };
        if (mode == ViewMode::id)
            return Color4{ color_id(index), 1.f };
        return Color4{ color_neighbors(state.coordination, max_neighbors), 1.f };
    }

}

View::View(Microstate const& live, Overlay overlay)
    : live_{ live }, displayed_{ &live }, overlay_{ std::move(overlay) }, states_{ live.size() },
      highlighted_{ std::make_unique<std::atomic_bool[]>(live.size()) }, spheres_{ live.size() },
      controls_{ live.geometry() }, diameter_{ controls_.spacing() }
{
    // Initialize even zero-valued sites: the renderer has not seen them yet.
    for (auto site : live.sites())
        states_.publish(site.index(), pack(capture(site)));
    states_.consume([this](std::size_t index, std::uint16_t value) {
        update(static_cast<lattice::Index>(index), unpack(value));
    });
}

View::~View() = default;

viewer::Replay* View::replay() noexcept { return replay_.get(); }
viewer::atomic::Replay& View::enable_replay(std::size_t limit)
{
    if (not replay_)
        replay_ = std::make_unique<viewer::atomic::Replay>(live_, *this, limit);
    return *replay_;
}

State View::capture(Microstate::Site const& site) noexcept
{
    return { site.element(), site.coordination() };
}

std::uint16_t View::pack(State state) noexcept
{
    return static_cast<std::uint16_t>(static_cast<unsigned>(state.element) |
        (static_cast<unsigned>(state.coordination) << 8));
}

State View::unpack(std::uint16_t value) noexcept
{
    return {static_cast<chemistry::Element>(value & 0xff),
        static_cast<Coordination>(value >> 8)};
}

void View::publish(Microstate::Site const& site) noexcept
{
    states_.publish_if_changed(site.index(), pack(capture(site)));
}

void View::publish_sites(std::span<lattice::Index const> sites, bool moves_atom, Microstate const& state)
{
    bool highlights_changed{};
    if (moves_atom and sites.size() == 2 and sites[0] != sites[1])
    {
        const bool first = highlighted_[sites[0]].load(std::memory_order_relaxed);
        const bool second = highlighted_[sites[1]].load(std::memory_order_relaxed);
        if (first != second)
        {
            highlighted_[sites[0]].store(second, std::memory_order_relaxed);
            highlighted_[sites[1]].store(first, std::memory_order_relaxed);
            highlights_changed = true;
        }
        const auto selected = selected_.load(std::memory_order_relaxed);
        // Spheres validates the mesh count against the signed GPU draw-count limit.
        const auto first_id{ static_cast<ObjectId>(sites[0] + 1) };
        const auto second_id{ static_cast<ObjectId>(sites[1] + 1) };
        if (selected == first_id)
            selected_.store(second_id, std::memory_order_release);
        else if (selected == second_id) selected_.store(first_id, std::memory_order_release);
    }
    for (auto index : sites)
    {
        publish(state.site(index));
        for (auto neighbor : state.neighbors(index))
            publish(neighbor);
    }
    // Highlight transport is a presentation change even for identical species.
    if (highlights_changed)
    {
        states_.mark(sites[0]);
        states_.mark(sites[1]);
    }
}

void View::update(lattice::Index index, State state)
{
    ui::add_element(elements_, state.element);
    const auto max_neighbors{ geometry().neighbor_count(index) };
    if (state.element == chemistry::Element::none or
        (not show_bulk_ and state.is_bulk(max_neighbors)))
    {
        spheres_.set(index, {});
        return;
    }
    const auto highlighted = highlighted_[index].load(std::memory_order_acquire);
    auto color = site_color(state, mode_, index, max_neighbors);
    if (highlighted)
        color *= 1.5f;
    spheres_.set(index, {to_magnum(geometry().position(index)),
        controls_.spacing() * .5f, color, static_cast<ObjectId>(index + 1)});
}

void View::update_all()
{
    for (std::size_t i{}; i < states_.size(); ++i)
        update(static_cast<lattice::Index>(i), unpack(states_.state(i)));
}

void View::update_overlays()
{
    std::vector<rendering::Sphere> overlays;
    std::vector<rendering::Line> paths;
    if (task_ == Task::pause and overlay_)
    {
        highlighted_sites_.clear();
        for (std::size_t i{}; i < states_.size(); ++i)
            if (highlighted_[i].load(std::memory_order_acquire))
                highlighted_sites_.push_back(static_cast<lattice::Index>(i));
        if (not highlighted_sites_.empty())
            overlay_(*displayed_, highlighted_sites_, overlays, paths);
    }
    for (auto& sphere : overlays)
        sphere.id = 0;
    spheres_.set_overlays(overlays);
    paths_.set(paths);
    overlays_dirty_ = false;
}

void View::synchronize(Task task)
{
    if (task != task_)
    {
        task_ = task;
        overlays_dirty_ = true;
    }
    if (states_.consume([this](std::size_t index, std::uint16_t value) {
        update(static_cast<lattice::Index>(index), unpack(value));
    }))
        if (task_ == Task::pause)
            overlays_dirty_ = true;
    if (overlays_dirty_)
        update_overlays();
}

void View::draw(Camera3D& camera, bool picking)
{
    const auto slice = controls_.slice();
    spheres_.draw(camera, picking, diameter_ / controls_.spacing(), slice);
    // Process paths are annotations, not sites; hide them in slab mode.
    if (not picking and task_ == Task::pause and not slice.enabled())
        paths_.draw(camera);
}

void View::select(ObjectId id)
{
    if (id == 0 or id > states_.size())
        return;
    // Read-only inspection is independent of tracking and safe during execution.
    if (task_ != Task::pause)
    {
        inspected_site_ = id;
        return;
    }

    auto const index = id - 1;
    const bool highlighted = not highlighted_[index].load(std::memory_order_relaxed);
    highlighted_[index].store(highlighted, std::memory_order_release);
    selected_.store(highlighted ? id : 0, std::memory_order_release);
    if (highlighted)
        inspected_site_.reset();
    else inspected_site_ = id; // Turning off a highlight does not dismiss inspection.
    states_.mark(index);
    overlays_dirty_ = true;
}

void View::clear_selection()
{
    if (task_ != Task::pause)
    {
        inspected_site_ = ObjectId{ 0 };
        return;
    }
    for (std::size_t i{}; i < states_.size(); ++i)
        if (highlighted_[i].exchange(false))
            states_.mark(i);
    selected_.store(0, std::memory_order_release);
    inspected_site_.reset();
    overlays_dirty_ = true;
}

void View::show_export_controls(Task task)
{
    ImGui::Separator();
    constexpr char const* button_label = "Export XYZ";
    const auto* label = show_bulk_ ? "All atoms" : "Surface atoms";
    const auto available = ImGui::GetContentRegionAvail().x;
    const auto label_width = ImGui::CalcTextSize(label).x;
    const auto spacing = ImGui::GetStyle().ItemSpacing.x;
    const auto button_width = ui::control_width(button_label, false);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    if (available >= label_width + spacing + button_width)
    {
        ImGui::SameLine();
        const auto remaining = ImGui::GetContentRegionAvail().x;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (remaining - button_width) / 2));
    }
    else
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (available - button_width) / 2));
    ImGui::BeginDisabled(task != Task::pause);
    if (ImGui::Button(button_label))
    {
        try
        {
#ifdef _WIN32
            const COMDLG_FILTERSPEC filters[] = {{L"XYZ Files (*.xyz)", L"*.xyz"}};
            auto selected = dialog::show_save_file_dialog_windows(L"Export microstate", L"microstate", L"xyz", filters, 1);
            const auto path = selected ? std::filesystem::path{ *selected } : std::filesystem::path{};
#else
            const std::filesystem::path path{"microstate"};
#endif
            if (not path.empty())
            {
                utility::file::write<utility::file::Type::xyz>(path, displayed_->to_xyz_file(show_bulk_));
                export_error_.clear();
            }
        }
        catch (std::exception const& e) { export_error_ = e.what(); }
    }
    ImGui::EndDisabled();
#ifndef _WIN32
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("Export to microstate.xyz");
#endif
    if (not export_error_.empty()) ImGui::TextWrapped("%s", export_error_.c_str());
}

void View::show_controls()
{
    constexpr std::pair<char const*, ViewMode> modes[]{
        {"Coordination", ViewMode::coordination},
        {"Element", ViewMode::elements},
#ifndef NDEBUG
        {"Site index", ViewMode::id},
#endif
    };
    const auto current = std::ranges::find_if(modes,
        [this](auto const& mode) { return mode.second == mode_; });
    ui::labeled_input("Color", ui::SiteControls::label_width());
    if (ImGui::BeginCombo("##color", current != std::end(modes) ? current->first : ""))
    {
        for (auto const& [label, mode] : modes)
        {
            const bool selected = mode == mode_;
            if (ImGui::Selectable(label, selected) and not selected)
            {
                mode_ = mode;
                update_all();
            }
            if (selected)
                ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    controls_.show(diameter_, controls_.spacing());
    if (mode_ == ViewMode::elements)
        ui::show_element_colors(elements_);
}

std::vector<PhysicalView::VisibilityControl> View::visibility_controls()
{
    return {{"Bulk atoms", &show_bulk_, [this] { update_all(); }}};
}

void View::show_inspection()
{
    if (not ImGui::CollapsingHeader("Inspection", ImGuiTreeNodeFlags_DefaultOpen)) return;
    const auto id = inspected_site_.value_or(selected_.load(std::memory_order_acquire));
    if (not id or id > states_.size())
    {
        ImGui::TextWrapped("Double-click an atom to inspect.");
        return;
    }
    const auto index = id - 1;
    const auto state = unpack(states_.state(index));
    const auto position = geometry().position(index);
    if (ui::begin_properties("Site properties"))
    {
#ifndef NDEBUG
        ui::property_row("Site index", std::format("{}", index));
#endif
        ui::property_row("Element", std::format("{} ({})", chemistry::element::name(state.element), chemistry::element::symbol(state.element)));
        ui::property_row("Coordination", std::format("{} / {}", state.coordination, geometry().neighbor_count(index)));
        ui::property_row("Position", std::format("x: {:nm;.5g}\ny: {:nm;.5g}\nz: {:nm;.5g}",
            position.x(), position.y(), position.z()));
        ImGui::EndTable();
    }
}
