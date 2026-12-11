#include "pch.h"

#include "core.h"

#include "gui.h"

#include "lattice/geometry.h"
#include "utility/file.h"
#include "viewer/bridge.h"
#include "viewer/scene/atoms.h"
#include "viewer/viewer.h"
#include "dialog/windows.h"

using namespace viewer;
using namespace physics::unit::literals;
using namespace lattice;
using namespace kmc;
using chemistry::Element;
using namespace Magnum::GL;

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
    if (viewer_.simulation() and viewer_.geometry())
        synchronize();
    newFrame();

    ImGui::SetNextWindowPos(ImVec2{ 4, 8 });
    ImGui::Begin("Kinetalis", nullptr, ImGuiWindowFlags_AlwaysAutoResize);

    if (viewer_.simulation() and viewer_.geometry())
    {
        show_simulation();
        show_model();
    }

    if (viewer_.geometry())
    {
        show_geometry(*viewer_.geometry());
        show_microstate();
        show_view();
    }

    if (viewer_.simulation() and viewer_.geometry())
        show_observables();

    ImGui::End();

    if (selected_site_ and viewer_.geometry())
        show_selection(*selected_site_, *viewer_.geometry());

    updateApplicationCursor(viewer_);

    drawFrame();
}

constexpr auto opened{ ImGuiTreeNodeFlags_DefaultOpen };
constexpr auto table{ ImGuiTableFlags_BordersInner | ImGuiTableFlags_SizingFixedFit };
constexpr auto logarithmic{ ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_NoRoundToFormat };
constexpr auto columns{ 2 }, left_width{ 110 }, right_width{ 120 };
using namespace ImGui;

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

            SetNextItemWidth(left_width + right_width);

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
    if (BeginTable("Simulation status", columns, table))
    {
        TableSetupColumn({}, {}, left_width);
        TableSetupColumn({}, {}, right_width);

        TableNextColumn();
        TextUnformatted("Algorithm");
        TableNextColumn();
        TextUnformatted("Kinetic Monte Carlo");

        TableNextColumn();
        TextUnformatted("Physical time");
        TableNextColumn();
        TextUnformatted(std::format("{:s;.6g}", status_.physical_time).c_str());

        TableNextColumn();
        TextUnformatted("Accepted steps");
        TableNextColumn();
        TextUnformatted(std::format(locale_, "{:L}", status_.step).c_str());

        TableNextColumn();
        TextUnformatted("Rejection fraction");
        TableNextColumn();
        Text("%.1f %%", 100.0 * status_.rejection_fraction.value());

        if (status_.step != 0)
        {
            TableNextColumn();
            TextUnformatted("Performance");
            TableNextColumn();
            TextUnformatted(std::format("{:ns;6g}/step", status_.run_duration / status_.step).c_str());
        }

        EndTable();
    }
}

void GUI::show_model()
{
    if (CollapsingHeader("Model", opened))
    {
        if (BeginTable("Model parameters", columns, table))
        {
            TableSetupColumn({}, {}, left_width);
            TableSetupColumn({}, {}, right_width);

            TableNextColumn();
            TextUnformatted("Temperature");
            TableNextColumn();
            TextUnformatted(std::format("{:K;.6g}", status_.temperature).c_str());

            EndTable();
        }
    }
}

void GUI::show_selection(lattice::Index index, Geometry const& lattice)
{
    auto const site{ lattice.site(index) };
    auto const state{ viewer_.bridge().state(index) };

    ImGui::SetNextWindowPos(ImVec2{ viewer_.windowSize().x() - 260.f, 8 });
    ImGui::Begin("Selected site", nullptr, ImGuiWindowFlags_AlwaysAutoResize);

    if (CollapsingHeader("Geometry", opened))
    {
        if (BeginTable("Selected site geometry", columns, table))
        {
            TableSetupColumn({}, {}, left_width);
            TableSetupColumn({}, {}, right_width);

            TableNextColumn();
            TextUnformatted("Site index");
            TableNextColumn();
            TextUnformatted(std::format(locale_, "{:L}", index).c_str());

            TableNextColumn();
            TextUnformatted("Position");
            TableNextColumn();
            TextUnformatted(std::format(
                "x: {:nm;.6g}\ny: {:nm;.6g}\nz: {:nm;.6g}",
                site.position().x(), site.position().y(), site.position().z()).c_str());

            TableNextColumn();
            TextUnformatted("Neighbors");
            TableNextColumn();
            TextUnformatted(std::format(locale_, "{:L}", lattice.neighbor_count(index)).c_str());

            EndTable();
        }
    }

    if (CollapsingHeader("Microstate", opened))
    {
        if (BeginTable("Selected site microstate", columns, table))
        {
            TableSetupColumn({}, {}, left_width);
            TableSetupColumn({}, {}, right_width);

            TableNextColumn();
            TextUnformatted("Element");
            TableNextColumn();
            Text("%s (%s)", name(state.element).data(), symbol(state.element).data());

            TableNextColumn();
            TextUnformatted("Coordination");
            TableNextColumn();
            Text("%i / %i", state.coordination, state.max_neighbors);

            EndTable();
        }
    }
    ImGui::End();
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
        Text("Camera");
        SameLine();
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

        if (BeginTable("Rendering performance", columns, table))
        {
            TableSetupColumn({}, {}, left_width);
            TableSetupColumn({}, {}, right_width);

            TableNextColumn();
            Text("Frame rate");
            TableNextColumn();
            Text("%.0f fps", GetIO().Framerate);

            EndTable();
        }
    }
}

void GUI::show_geometry(Geometry const& lattice)
{
    if (CollapsingHeader("Geometry", opened))
    {
        if (BeginTable("Geometry properties", columns, table))
        {
            TableSetupColumn({}, {}, left_width);
            TableSetupColumn({}, {}, right_width);

            TableNextColumn();
            TextUnformatted("Bravais lattice");
            TableNextColumn();
            TextUnformatted(magic_enum::enum_name(lattice.unit_cell().bravais()).data());

            TableNextColumn();
            TextUnformatted("Dimensions");
            TableNextColumn();
            TextUnformatted(std::format("{:nm;.6g}", lattice.shape().parameters()).c_str());

            TableNextColumn();
            TextUnformatted("Sites");
            TableNextColumn();
            TextUnformatted(std::format(locale_, "{:L}", lattice.size()).c_str());

            TableNextColumn();
            TextUnformatted("Box surface area");
            TableNextColumn();
            TextUnformatted(std::format("{:nm;.6g}", lattice.shape().surface_area()).c_str());

            TableNextColumn();
            TextUnformatted("Volume");
            TableNextColumn();
            TextUnformatted(std::format("{:nm;.6g}", lattice.shape().volume()).c_str());

            TableNextColumn();
            TextUnformatted("Periodic axes");
            TableNextColumn();
            auto const axes{ magic_enum::enum_flags_name(lattice.periodic_boundaries(), ',') };
            TextUnformatted(axes.empty() ? "None" : axes.c_str());

            EndTable();
        }
    }
}

void GUI::show_microstate()
{
    if (CollapsingHeader("Microstate", opened))
    {
        TextUnformatted("Representation: Atomic");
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
        if (BeginTable("Observable status", columns, table))
        {
            TableSetupColumn({}, {}, left_width);
            TableSetupColumn({}, {}, right_width);
            extension->show_status();
            EndTable();
        }
        extension->draw();
    }
}
