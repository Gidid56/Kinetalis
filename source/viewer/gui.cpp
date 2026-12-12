#include "pch.h"

#include "core.h"

#include "gui.h"

#include "lattice/geometry.h"
#include "viewer/viewer.h"
#include "scientific/plots.h"

#include <algorithm>
#include <cfloat>
#include <string_view>
#include "utility/enums.h"

using namespace viewer;
using namespace physics::unit::literals;
using namespace lattice;
using namespace Magnum::GL;

using namespace ImGui;

namespace
{
    constexpr auto opened{ ImGuiTreeNodeFlags_DefaultOpen };
    constexpr auto table{ ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp };
    constexpr auto logarithmic{ ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_NoRoundToFormat };

    float property_label_width()
    {
        return std::max({ CalcTextSize("Rejection fraction").x,
                          CalcTextSize("Representation").x,
                          CalcTextSize("Bravais lattice").x,
                          CalcTextSize("Accepted steps").x });
    }

    float property_value_width()
    {
        // Reserve room for typical single-line values rather than matching label width.
        return std::max({ CalcTextSize("1.2345e+08 s").x,
                          CalcTextSize("4,294,967,294").x,
                          CalcTextSize("x: -123.456 nm").x,
                          CalcTextSize("9999 ns/step").x,
                          CalcTextSize("Representation").x });
    }

    void set_next_panel(bool right, bool two_panels)
    {
        const auto* viewport{ GetMainViewport() };
        constexpr float margin{ 8.0f };
        const auto available_width{ std::max(1.0f, viewport->WorkSize.x - 2 * margin) };
        const auto available_height{ std::max(1.0f, viewport->WorkSize.y - 2 * margin) };

        // Keep the two side panels independent of their contents and leave the scene visible.
        const auto width_limit{ two_panels ? 0.46f * available_width : available_width };
        const auto& style{ GetStyle() };
        const auto preferred_width{ right
            ? 24.0f * GetFontSize()
            : property_label_width() + 0.875f * property_value_width()
                + 4 * style.CellPadding.x + 2 * style.WindowPadding.x
                + style.ScrollbarSize };
        const auto width{ std::min(preferred_width, width_limit) };
        SetNextWindowSize({ width, 0.0f }, ImGuiCond_FirstUseEver);
        SetNextWindowSizeConstraints({ 0.0f, 0.0f }, { available_width, available_height });
        SetNextWindowPos(
            { viewport->WorkPos.x + (right ? viewport->WorkSize.x - margin : margin),
              viewport->WorkPos.y + margin },
            ImGuiCond_FirstUseEver, { right ? 1.0f : 0.0f, 0.0f });
    }

    bool begin_properties(char const* id, bool observable = false)
    {
        const auto available{ GetContentRegionAvail().x };
        if (not BeginTable(id, 2, table))
            return false;

        if (observable)
        {
            const auto label_width{ std::min(CalcTextSize("Observable").x + GetStyle().CellPadding.x,
                0.48f * available) };
            TableSetupColumn("Property", ImGuiTableColumnFlags_WidthFixed, label_width);
            TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
        }
        else
        {
            const auto label_width{ std::min(property_label_width(), 0.60f * available) };
            TableSetupColumn("Property", ImGuiTableColumnFlags_WidthFixed, label_width);
            TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
        }
        return true;
    }

    // Keep neighboring controls on one row only when the next item fits.
    void same_line_if_fits(char const* label, bool framed = true)
    {
        const auto item_width{ CalcTextSize(label).x + (framed
            ? GetFrameHeight() + GetStyle().ItemInnerSpacing.x
            : 2 * GetStyle().FramePadding.x) };
        if (GetContentRegionAvail().x - (GetItemRectMax().x - GetCursorScreenPos().x)
            >= GetStyle().ItemSpacing.x + item_width)
            SameLine();
    }

    void cell_text(std::string_view value)
    {
        PushTextWrapPos(GetCursorPosX() + std::max(1.0f, GetContentRegionAvail().x));
        TextUnformatted(value.data(), value.data() + value.size());
        PopTextWrapPos();
    }

    void property_row(std::string_view label, std::string_view value)
    {
        TableNextRow();
        TableSetColumnIndex(0);
        cell_text(label);
        TableSetColumnIndex(1);
        cell_text(value);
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
            physical->show_properties(viewer_.controller().task());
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
    if (not CollapsingHeader("Simulation", opened)) return;
    auto& controller = viewer_.controller();
    auto selected = static_cast<int>(controller.task());
    RadioButton("Run", &selected, static_cast<int>(Task::run));
    same_line_if_fits("Pause");
    RadioButton("Pause", &selected, static_cast<int>(Task::pause));
    if (controller.can_replay())
    {
        same_line_if_fits("Replay");
        RadioButton("Replay", &selected, static_cast<int>(Task::replay));
    }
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
        property_row("Accepted steps", std::format("{}", coordinates.step));
        property_row("Attempts", std::format("{}", coordinates.attempts));
        property_row("Rejection fraction", std::format("{:.1f}%", 100 * progress.rejection_fraction));
        if (coordinates.time_seconds)
            property_row("Physical time", std::format("{:.5g} s", *coordinates.time_seconds));
        if (coordinates.sweeps)
            property_row("Sweeps", std::format("{:.5g}", *coordinates.sweeps));
        property_row("Runtime", std::format("{:.5g} s", coordinates.runtime_seconds));
        if (coordinates.step)
            property_row("Performance", std::format("{:.4g} ns/step", 1e9 * coordinates.runtime_seconds / coordinates.step));
        if (controller.can_replay())
            property_row("Displayed step", std::format("{}", controller.playback_step()));
        for (auto const& [key, value] : progress.properties) property_row(key, value);
        EndTable();
    }
    const auto error = controller.error();
    if (not error.empty()) TextWrapped("Worker error: %s", error.c_str());
}

void GUI::show_view()
{
    if (not CollapsingHeader("View", opened)) return;
    Checkbox("Scene", &show_scene_);
    same_line_if_fits("Axes");
    Checkbox("Axes", &show_axes_);
    same_line_if_fits("Boundary");
    Checkbox("Boundary", &show_frame_);
    Separator();
    viewer_.physical()->show_controls();
    Separator();
    TextUnformatted("Camera");
    if (Button("-X")) viewer_.align_camera_to(-math::Vector<3>::unit_x());
    SameLine(); if (Button("+X")) viewer_.align_camera_to(math::Vector<3>::unit_x());
    SameLine(); if (Button("-Y")) viewer_.align_camera_to(-math::Vector<3>::unit_y());
    SameLine(); if (Button("+Y")) viewer_.align_camera_to(math::Vector<3>::unit_y());
    SameLine(); if (Button("-Z")) viewer_.align_camera_to(-math::Vector<3>::unit_z());
    SameLine(); if (Button("+Z")) viewer_.align_camera_to(math::Vector<3>::unit_z());
    Text("%.0f fps", GetIO().Framerate);
}

void GUI::show_geometry(Geometry const& lattice)
{
    if (CollapsingHeader("Geometry", opened) and begin_properties("Geometry properties"))
    {
        property_row("Bravais lattice", magic_enum::enum_name(lattice.unit_cell().bravais()));
        auto const& dimensions = lattice.shape().parameters();
        property_row("Dimensions", std::format("x: {:nm;.5g}\ny: {:nm;.5g}\nz: {:nm;.5g}",
            dimensions.x(), dimensions.y(), dimensions.z()));
        property_row("Sites", std::format("{}", lattice.size()));
        auto const axes = magic_enum::enum_flags_name(lattice.periodic_boundaries(), ' ');
        property_row("Periodic axes", axes.empty() ? "None" : axes.c_str());
        EndTable();
    }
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
