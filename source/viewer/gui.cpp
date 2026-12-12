#include "pch.h"

#include "core.h"

#include "gui.h"

#include "lattice/geometry.h"
#include "viewer/viewer.h"
#include "scientific/plots.h"
#include "property_table.h"
#include "control_layout.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <string_view>
#include "utility/enums.h"

using namespace viewer;
using namespace physics::unit::literals;
using namespace lattice;
using namespace Magnum::GL;

using namespace ImGui;
using namespace viewer::ui;

namespace
{
    constexpr auto opened{ ImGuiTreeNodeFlags_DefaultOpen };
    constexpr auto logarithmic{ ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_NoRoundToFormat };

    void set_next_panel(bool right, bool two_panels)
    {
        const auto* viewport{ GetMainViewport() };
        constexpr float margin{ 8.0f };
        const auto available_width{ std::max(1.0f, viewport->WorkSize.x - 2 * margin) };
        const auto available_height{ std::max(1.0f, viewport->WorkSize.y - 2 * margin) };

        // Keep the two side panels independent of their contents and leave the scene visible.
        const auto width_limit{ two_panels ? (right ? 0.60f : 0.40f) * available_width : available_width };
        const auto& style{ GetStyle() };
        const auto preferred_width{ right
            ? 27.0f * GetFontSize()
            : property_label_width() + property_value_scale * property_value_width()
                + 4 * style.CellPadding.x + 2 * style.WindowPadding.x
                + style.ScrollbarSize };
        const auto width{ std::min(preferred_width, width_limit) };
        SetNextWindowSize({ width, 0.0f }, ImGuiCond_Always);
        SetNextWindowSizeConstraints({ width, 0.0f }, { width, available_height });
        SetNextWindowPos(
            { viewport->WorkPos.x + (right ? viewport->WorkSize.x - margin : margin),
              viewport->WorkPos.y + margin },
            ImGuiCond_Always, { right ? 1.0f : 0.0f, 0.0f });
    }


}


GUI::GUI(Viewer& app, ImGuiContext* context)
    : Magnum::ImGuiIntegration::Context{ *context,
          Vector2{ app.windowSize() } / app.dpiScaling(),
          app.windowSize(),
          app.framebufferSize() },
      viewer_{ app }
{ }

void GUI::reset() { history_.clear(); }

void GUI::draw()
{
    auto* session = viewer_.session();
    auto* physical = viewer_.physical();
    if (session) history_.consume(session->samples().consume());
    newFrame();

    set_next_panel(false, session != nullptr);
    if (ImGui::Begin("Kinetalis", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        if (session) show_simulation();
        if (physical)
        {
            show_geometry(physical->geometry());
            show_view();
            physical->show_inspection();
        }
    }
    ImGui::End();

    if (session)
    {
        set_next_panel(true, true);
        if (ImGui::Begin("Observables", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
            show_observables();
        ImGui::End();
    }

    updateApplicationCursor(viewer_);
    drawFrame();
}

void GUI::show_simulation()
{
    const auto algorithm = viewer_.session()->algorithm_name();
    const auto title = algorithm.empty() ? std::string{"Simulation###Simulation"}
        : std::format("{} simulation###Simulation", algorithm);
    if (not CollapsingHeader(title.c_str(), opened)) return;
    auto& controller = viewer_.controller();
    auto selected = static_cast<int>(controller.task());
    constexpr std::pair<char const*, Task> tasks[]{
        {"Run", Task::run}, {"Pause", Task::pause}, {"Replay", Task::replay}
    };
    centered_controls(controller.can_replay() ? std::size(tasks) : std::size(tasks) - 1,
        [&](auto i) { return control_width(tasks[i].first); },
        [&](auto i) { RadioButton(tasks[i].first, &selected, static_cast<int>(tasks[i].second)); });
    if (static_cast<Task>(selected) != controller.task())
        controller.request(static_cast<Task>(selected));
    if (controller.task() == Task::replay)
    {
        auto rate = controller.replay_rate();
        SetNextItemWidth(-FLT_MIN);
        if (SliderInt("##rate", &rate, -10'000'000, 10'000'000, "%i steps/s", logarithmic))
            controller.set_replay_rate(rate);
    }

    auto const& progress = history_.progress;
    auto const& coordinates = progress.coordinates;
    if (begin_properties("Simulation status"))
    {
        if (controller.task() == Task::replay)
            property_row("Displayed step", std::format("{}", controller.playback_step()));
        else
            property_row("Accepted steps", std::format("{}", coordinates.step));
        property_row("Rejection fraction", std::format("{:.1f}%", 100 * progress.rejection_fraction));
        if (coordinates.time_seconds)
            property_row("Physical time", std::format("{:.5g} s", *coordinates.time_seconds));
        if (coordinates.sweeps)
            property_row("Sweeps", std::format("{:.5g}", *coordinates.sweeps));
        property_row("Runtime", std::format("{:.5g} s", coordinates.runtime_seconds));
        if (coordinates.step)
            property_row("Performance", std::format("{:.4g} ns/step", 1e9 * coordinates.runtime_seconds / coordinates.step));
        for (auto const& [key, value] : progress.properties) property_row(key, value);
        EndTable();
    }
    const auto error = controller.error();
    if (not error.empty()) TextWrapped("Worker error: %s", error.c_str());
}

void GUI::show_view()
{
    if (not CollapsingHeader("View", opened)) return;
    viewer_.physical()->show_controls();
    Separator();
    auto visibility = viewer_.physical()->visibility_controls();
    visibility.push_back({"Axes", &show_axes_});
    visibility.push_back({"Boundary", &show_frame_});
    visibility.push_back({"Scene", &show_scene_});
    std::sort(visibility.begin(), visibility.end(), [](auto const& lhs, auto const& rhs) {
        return std::string_view{lhs.label} < std::string_view{rhs.label};
    });
    centered_controls(visibility.size(),
        [&](auto i) { return control_width(visibility[i].label); },
        [&](auto i) {
            auto& item = visibility[i];
            if (Checkbox(item.label, item.checked) and item.on_change)
                item.on_change();
        });
    Separator();
    TextUnformatted("Align camera");
    constexpr char const* directions[]{"-X", "+X", "-Y", "+Y", "-Z", "+Z"};
    const math::Vector<3> axes[]{
        -math::Vector<3>::unit_x(), math::Vector<3>::unit_x(),
        -math::Vector<3>::unit_y(), math::Vector<3>::unit_y(),
        -math::Vector<3>::unit_z(), math::Vector<3>::unit_z()
    };
    centered_controls(std::size(directions),
        [&](auto i) { return control_width(directions[i], false); },
        [&](auto i) { if (Button(directions[i])) viewer_.align_camera_to(axes[i]); });
    if (begin_properties("View status"))
    {
        property_row("Framerate", std::format("{:.0f} fps", GetIO().Framerate));
        EndTable();
    }
}

void GUI::show_geometry(Geometry const& lattice)
{
    if (not CollapsingHeader("Geometry", opened)) return;
    if (begin_properties("Geometry properties"))
    {
        const auto bravais = lattice.unit_cell().bravais();
        property_row("Bravais lattice", std::format("{} ({})", lattice::name(bravais), magic_enum::enum_name(bravais)));
        auto const& dimensions = lattice.shape().parameters();
        property_row("Dimensions", std::format("x: {:nm;.5g}\ny: {:nm;.5g}\nz: {:nm;.5g}",
            dimensions.x(), dimensions.y(), dimensions.z()));
        property_row("Sites", std::format("{}", lattice.size()));
        auto const axes = magic_enum::enum_flags_name(lattice.periodic_boundaries(), ' ');
        property_row("Periodic axes", axes.empty() ? "None" : axes.c_str());
        EndTable();
    }
    viewer_.physical()->show_export_controls(viewer_.controller().task());
}

void GUI::show_observables()
{
    for (auto const& [source, data] : history_.scalars)
    {
        if (data.second.empty()) continue;
        PushID(static_cast<int>(source));
        if (begin_properties("Scalars", true))
        {
            for (auto const& [name, value] : data.second) property_row(name, value);
            EndTable();
        }
        PopID();
    }
    draw_plots(history_);
}
