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

    void set_next_panel(bool right, float font_width, bool two_panels)
    {
        const auto* viewport{ GetMainViewport() };
        constexpr float margin{ 8.0f };
        const auto available_width{ std::max(1.0f, viewport->WorkSize.x - 2 * margin) };
        const auto available_height{ std::max(1.0f, viewport->WorkSize.y - 2 * margin) };

        // Keep the two side panels independent of their contents and leave the scene visible.
        const auto width_limit{ two_panels ? 0.46f * available_width : available_width };
        const auto width{ std::min(font_width * GetFontSize(), width_limit) };
        SetNextWindowSize({ width, 0.0f });
        SetNextWindowSizeConstraints({ 0.0f, 0.0f }, { available_width, available_height });
        SetNextWindowPos(
            { viewport->WorkPos.x + (right ? viewport->WorkSize.x - margin : margin),
              viewport->WorkPos.y + margin },
            ImGuiCond_Always, { right ? 1.0f : 0.0f, 0.0f });
    }

    bool begin_properties(char const* id, bool selected = false)
    {
        const auto available{ GetContentRegionAvail().x };
        if (not BeginTable(id, 2, table))
            return false;

        const auto preferred{ selected
            ? CalcTextSize("Coordination").x
            : std::max({ CalcTextSize("Dealloying regime").x,
                         CalcTextSize("Rejection fraction").x,
                         CalcTextSize("Box surface area").x }) };
        const auto label_width{ std::min(preferred + GetStyle().CellPadding.x,
            0.48f * available) };
        TableSetupColumn("Property", ImGuiTableColumnFlags_WidthFixed, label_width);
        TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
        return true;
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
    const bool show_inspection{ has_observables or has_selection };

    if (has_simulation)
        synchronize();
    newFrame();

    set_next_panel(false, 18.0f, show_inspection);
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
        }
    }
    ImGui::End();

    if (show_inspection)
    {
        set_next_panel(true, has_observables ? 24.0f : 18.0f, true);
        if (ImGui::Begin("Inspection", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            if (has_selection and CollapsingHeader("Selected site", opened))
                show_selection(*selected_site_, *viewer_.geometry());
            if (has_observables)
                show_observables();
        }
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
        SameLine();
        RadioButton("Pause", &selected_task, static_cast<int>(Task::pause));
        SameLine();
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
        property_row("Algorithm", "Kinetic Monte Carlo");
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

    PushID("selected_site");
    if (TreeNodeEx("Geometry", opened))
    {
        if (begin_properties("Selected site geometry", true))
        {
            property_row("Site index", std::format(locale_, "{:L}", index));
            property_row("Position", std::format(
                "x: {:nm;.6g}\ny: {:nm;.6g}\nz: {:nm;.6g}",
                site.position().x(), site.position().y(), site.position().z()));
            property_row("Neighbors", std::format(locale_, "{:L}", lattice.neighbor_count(index)));
            EndTable();
        }
        TreePop();
    }

    if (TreeNodeEx("Microstate", opened))
    {
        if (begin_properties("Selected site microstate", true))
        {
            property_row("Element", std::format("{} ({})", name(state.element), symbol(state.element)));
            property_row("Coordination", std::format("{} / {}", state.coordination, state.max_neighbors));
            EndTable();
        }
        TreePop();
    }
    PopID();
}

void GUI::show_view()
{
    if (CollapsingHeader("View", opened))
    {
        auto& atoms{ viewer_.atoms() };

        auto view_mode{ magic_enum::enum_integer(atoms.view_mode()) };
        TextUnformatted("Color by");
        RadioButton("Element", &view_mode, std::to_underlying(ViewMode::elements));
        SameLine();
        RadioButton("Coordination", &view_mode, std::to_underlying(ViewMode::coordination));

#ifndef NDEBUG
        RadioButton("Site index", &view_mode, std::to_underlying(ViewMode::id));
#endif

        Separator();
        atoms.set(ViewMode{ view_mode });

        auto show_bulk{ atoms.show_bulk() };
        Checkbox("Axes", &show_axes_);
        SameLine();
        Checkbox("Bulk atoms", &show_bulk);
        atoms.set_show_bulk(show_bulk);
        SameLine();
        Checkbox("Boundary", &show_frame_);

        Separator();
        TextUnformatted("Camera");
        if (Button("-X"))
            viewer_.align_camera_to(-math::Vector<3>::unit_x());
        SameLine();
        if (Button("+X"))
            viewer_.align_camera_to(math::Vector<3>::unit_x());
        SameLine();
        if (Button("-Y"))
            viewer_.align_camera_to(-math::Vector<3>::unit_y());
        SameLine();
        if (Button("+Y"))
            viewer_.align_camera_to(math::Vector<3>::unit_y());
        SameLine();
        if (Button("-Z"))
            viewer_.align_camera_to(-math::Vector<3>::unit_z());
        SameLine();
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
        property_row("Box surface area", std::format("{:nm;.6g}", lattice.shape().surface_area()));
        property_row("Volume", std::format("{:nm;.6g}", lattice.shape().volume()));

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
    if (auto const* extension{ viewer_.extension() };
        extension and CollapsingHeader("Observables", opened))
    {
        if (begin_properties("Observable status"))
        {
            extension->show_status();
            EndTable();
        }
        extension->draw();
    }
}
