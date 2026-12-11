#include "pch.h"

#include "core.h"

#include "gui.h"

#include "lattice/geometry.h"
#include "utility/file.h"
#include "viewer/bridge.h"
#include "viewer/scene/atoms.h"
#include "viewer/viewer.h"
#include "dialog/windows.h"

#include <algorithm>
#include <cfloat>
#include <string_view>

using namespace viewer;
using namespace physics::unit::literals;
using namespace lattice;
using namespace kmc;
using chemistry::Element;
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
                          CalcTextSize("Silver (Ag)").x });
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
        SetNextWindowSize({ width, 0.0f });
        SetNextWindowSizeConstraints({ 0.0f, 0.0f }, { available_width, available_height });
        SetNextWindowPos(
            { viewport->WorkPos.x + (right ? viewport->WorkSize.x - margin : margin),
              viewport->WorkPos.y + margin },
            ImGuiCond_Always, { right ? 1.0f : 0.0f, 0.0f });
    }

    bool begin_properties(char const* id, bool observable = false)
    {
        const auto available{ GetContentRegionAvail().x };
        if (not BeginTable(id, 2, table))
            return false;

        if (observable)
        {
            const auto label_width{ std::min(CalcTextSize("Dealloying regime").x + GetStyle().CellPadding.x,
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

void GUI::reset()
{
    status_ = {};
    selected_site_.reset();
    pending_samples_.clear();
}

void GUI::synchronize()
{
    if (viewer_.bridge().consume_gui(status_, pending_samples_))
    {
        if (auto* extension{ viewer_.extension() })
            extension->synchronize(status_, pending_samples_);
        pending_samples_.clear();
    }
}

void GUI::draw()
{
    const bool has_geometry{ viewer_.geometry() != nullptr };
    const bool has_simulation{ has_geometry and viewer_.simulation() != nullptr };
    const bool has_observables{ has_simulation and viewer_.extension() != nullptr };
    const bool has_selection{ has_geometry and selected_site_.has_value() };

    if (has_simulation)
        synchronize();
    newFrame();

    set_next_panel(false, has_observables);
    if (ImGui::Begin("Kinetalis", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        if (has_simulation)
        {
            show_simulation();
            show_model();
        }

        if (has_geometry)
        {
            show_geometry(*viewer_.geometry());
            show_microstate();
            show_view();
            if (has_selection and CollapsingHeader("Inspection", opened))
                show_selection(*selected_site_, *viewer_.geometry());
        }
    }
    ImGui::End();

    if (has_observables)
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
    if (CollapsingHeader("Simulation", opened))
    {
        auto& bridge{ viewer_.bridge() };

        auto selected_task{ static_cast<int>(bridge.task()) };

        RadioButton("Run", &selected_task, static_cast<int>(Task::run));
        same_line_if_fits("Pause");
        RadioButton("Pause", &selected_task, static_cast<int>(Task::pause));
        same_line_if_fits("Replay");
        RadioButton("Replay", &selected_task, static_cast<int>(Task::replay));

        const auto requested_task{ static_cast<Task>(selected_task) };

        if (requested_task != bridge.task())
            bridge.request_task(requested_task);

        if (requested_task == Task::replay)
        {
            auto step_rate{ bridge.replay_rate() };

            SetNextItemWidth(-FLT_MIN);

            if (SliderInt("##replay_rate", &step_rate, -10'000'000, 10'000'000, "%i steps/s", logarithmic))
            {
                bridge.set_replay_rate(step_rate);
            }
        }

        show_simulation_status();
    }
}

void GUI::show_simulation_status()
{
    if (begin_properties("Simulation status"))
    {
        property_row("Algorithm", "KMC");
        property_row("Physical time", std::format("{:s;.5g}", status_.physical_time));
        property_row("Accepted steps", std::format(locale_, "{:L}", status_.step));
        property_row("Rejection fraction", std::format("{:%;.1f}", status_.rejection_fraction));

        if (status_.step != 0)
            property_row("Performance",
                std::format("{:ns;.4g}/step", status_.run_duration / status_.step));

        EndTable();
    }
}

void GUI::show_model()
{
    if (CollapsingHeader("Model", opened) and begin_properties("Model parameters"))
    {
        property_row("Temperature", std::format("{:K;.6g}", status_.temperature));
        EndTable();
    }
}

void GUI::show_selection(lattice::Index index, Geometry const& lattice)
{
    auto const site{ lattice.site(index) };
    auto const state{ viewer_.bridge().state(index) };

    if (begin_properties("Selected site"))
    {
#ifndef NDEBUG
        property_row("Site index", std::format(locale_, "{:L}", index));
#endif
        property_row("Element", std::format("{} ({})", name(state.element), symbol(state.element)));
        property_row("Coordination", std::format("{} / {}", state.coordination, state.max_neighbors));
        property_row("Position", std::format(
            "x: {:nm;.5g}\ny: {:nm;.5g}\nz: {:nm;.5g}",
            site.position().x(), site.position().y(), site.position().z()));
#ifndef NDEBUG
        property_row("Neighbors", std::format(locale_, "{:L}", lattice.neighbor_count(index)));
#endif
        EndTable();
    }
}

void GUI::show_view()
{
    if (CollapsingHeader("View", opened))
    {
        auto& atoms{ viewer_.atoms() };

        auto view_mode{ magic_enum::enum_integer(atoms.view_mode()) };
        TextUnformatted("Color by");
        RadioButton("Element", &view_mode, std::to_underlying(ViewMode::elements));
        same_line_if_fits("Coordination");
        RadioButton("Coordination", &view_mode, std::to_underlying(ViewMode::coordination));

#ifndef NDEBUG
        RadioButton("Site index", &view_mode, std::to_underlying(ViewMode::id));
#endif

        Separator();
        atoms.set(ViewMode{ view_mode });

        auto show_bulk{ atoms.show_bulk() };
        Checkbox("Axes", &show_axes_);
        same_line_if_fits("Bulk atoms");
        Checkbox("Bulk atoms", &show_bulk);
        atoms.set_show_bulk(show_bulk);
        same_line_if_fits("Boundary");
        Checkbox("Boundary", &show_frame_);

        Separator();
        TextUnformatted("Camera");
        if (Button("-X"))
            viewer_.align_camera_to(-math::Vector<3>::unit_x());
        same_line_if_fits("+X", false);
        if (Button("+X"))
            viewer_.align_camera_to(math::Vector<3>::unit_x());
        same_line_if_fits("-Y", false);
        if (Button("-Y"))
            viewer_.align_camera_to(-math::Vector<3>::unit_y());
        same_line_if_fits("+Y", false);
        if (Button("+Y"))
            viewer_.align_camera_to(math::Vector<3>::unit_y());
        same_line_if_fits("-Z", false);
        if (Button("-Z"))
            viewer_.align_camera_to(-math::Vector<3>::unit_z());
        same_line_if_fits("+Z", false);
        if (Button("+Z"))
            viewer_.align_camera_to(math::Vector<3>::unit_z());
        Separator();

        if (begin_properties("Rendering performance"))
        {
            property_row("Frame rate", std::format("{:.0f} fps", GetIO().Framerate));
            EndTable();
        }
    }
}

void GUI::show_geometry(Geometry const& lattice)
{
    if (CollapsingHeader("Geometry", opened) and begin_properties("Geometry properties"))
    {
        property_row("Bravais lattice", magic_enum::enum_name(lattice.unit_cell().bravais()));
        auto const& dimensions{ lattice.shape().parameters() };
        property_row("Dimensions", std::format(
            "x: {:nm;.5g}\ny: {:nm;.5g}\nz: {:nm;.5g}",
            dimensions.x(), dimensions.y(), dimensions.z()));
        property_row("Sites", std::format(locale_, "{:L}", lattice.size()));

        auto const axes{ magic_enum::enum_flags_name(lattice.periodic_boundaries(), ' ') };
        property_row("Periodic axes", axes.empty() ? "None" : axes.c_str());
        EndTable();
    }
}

void GUI::show_microstate()
{
    if (CollapsingHeader("Microstate", opened))
    {
        if (begin_properties("Microstate properties"))
        {
            property_row("Representation", "Atomic");
            EndTable();
        }
        BeginDisabled(viewer_.bridge().task() != Task::pause);

        if (Button("Export XYZ"))
        {
            // Define filter list
            const COMDLG_FILTERSPEC filters[] = {
                { L"XYZ Files (*.xyz)", L"*.xyz" },
                { L"All Files (*.*)", L"*.*" },
            };

            if (auto path_string{ viewer::dialog::show_save_file_dialog_windows(
                    L"Export microstate",
                    L"microstate",
                    L"xyz",
                    filters,
                    (UINT)std::size(filters)) })
            {
                std::filesystem::path path{ *path_string };
                utility::file::write<utility::file::Type::xyz>(
                    path,
                    viewer_.bridge().displayed_microstate().to_xyz_file(viewer_.atoms().show_bulk()));
            }
        }
        if (IsItemHovered())
            SetTooltip("Export the displayed microstate; bulk atoms are included when shown.");
        EndDisabled();
    }
}

void GUI::show_observables()
{
    if (auto const* extension{ viewer_.extension() })
    {
        if (begin_properties("Observable status", true))
        {
            extension->show_status();
            EndTable();
        }
        extension->draw();
    }
}
