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
    if (viewer_.simulation() and viewer_.lattice())
        synchronize();
    newFrame();

    ImGui::SetNextWindowPos(ImVec2{ 4, 8 });
    ImGui::Begin("Kinetalis", nullptr, ImGuiWindowFlags_AlwaysAutoResize);

    if (viewer_.simulation() and viewer_.lattice())
    {
        show_simulation_controls();
        show_simulation_status();
    }

    if (viewer_.lattice())
    {
        show_viewer_controls();
        show_lattice_stats(*viewer_.lattice());
    }

    if (viewer_.simulation() and viewer_.lattice())
        if (auto const* extension{ viewer_.extension() })
            extension->draw();

    ImGui::End();

    if (selected_site_ and viewer_.lattice())
        show_selection(*selected_site_, *viewer_.lattice());

    updateApplicationCursor(viewer_);

    drawFrame();
}

constexpr auto opened{ ImGuiTreeNodeFlags_DefaultOpen };
constexpr auto table{ ImGuiTableFlags_BordersInner | ImGuiTableFlags_SizingFixedFit };
constexpr auto logarithmic{ ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_NoRoundToFormat };
constexpr auto columns{ 2 }, left_width{ 110 }, right_width{ 120 };
using namespace ImGui;

void GUI::show_simulation_controls()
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

            PushItemWidth(left_width + right_width);

            if (SliderInt("", &step_rate, -10'000'000, 10'000'000, "%i steps/s", logarithmic))
            {
                bridge.set_replay_rate(step_rate);
            }
        }
    }
}

void GUI::show_simulation_status()
{
    if (BeginTable("KMC Simulation", columns, table))
    {
        TableSetupColumn({}, {}, left_width);
        TableSetupColumn({}, {}, right_width);

        TableNextColumn();
        TextUnformatted("Step");
        TableNextColumn();
        TextUnformatted(std::format(locale_, "{:L}", status_.step).c_str());

        TableNextColumn();
        TextUnformatted("Rejections");
        TableNextColumn();
        Text("%.1f %%", 100.0 * status_.rejection_fraction.value());

        if (status_.step != 0)
        {
            TableNextColumn();
            TextUnformatted("Performance");
            TableNextColumn();
            TextUnformatted(std::format("{:ns;6g}/step", status_.run_duration / status_.step).c_str());
        }

        if (auto const* extension{ viewer_.extension() })
            extension->show_status();

        EndTable();
    }

    if (CollapsingHeader("Physics", opened))
    {
        if (BeginTable("Physics", columns, table))
        {
            TableSetupColumn({}, {}, left_width);
            TableSetupColumn({}, {}, right_width);

            TableNextColumn();
            TextUnformatted("Time");
            TableNextColumn();
            TextUnformatted(std::format("{:s;.6g}", status_.physical_time).c_str());

            TableNextColumn();
            TextUnformatted("Temperature");
            TableNextColumn();
            TextUnformatted(std::format("{:;.6g}", status_.temperature).c_str());

            EndTable();
        }
    }
}

void GUI::show_selection(lattice::Index index, Geometry const& lattice)
{
    auto const& site{ lattice.sites().at(index) };
    auto const state{ viewer_.bridge().state(index) };

    ImGui::SetNextWindowPos(ImVec2{ viewer_.windowSize().x() - 230.f, 8 });
    ImGui::Begin("Selection", nullptr, ImGuiWindowFlags_AlwaysAutoResize);

    if (CollapsingHeader("Site", opened))
    {
        if (BeginTable("Site", columns, table))
        {
            TableSetupColumn({}, {}, left_width - 20);
            TableSetupColumn({}, {}, right_width + 20);

            TableNextColumn();
            TextUnformatted("Element");
            TableNextColumn();
            Text("%s (%s)", name(state.element).data(), symbol(state.element).data());

            TableNextColumn();
            TextUnformatted("Coordination");
            TableNextColumn();
            Text("%i / %i", state.coordination, state.max_neighbors);

            TableNextColumn();
            TextUnformatted("Position");
            TableNextColumn();
            TextUnformatted(
                std::format(
                    "x: {:nm;.6g}\ny: {:nm;.6g}\nz: {:nm;.6g}",
                    site.position().x(),
                    site.position().y(),
                    site.position().z())
                    .c_str());

            TableNextColumn();
            TextUnformatted("Index");
            TableNextColumn();
            TextUnformatted(std::format(locale_, "{:L}", index).c_str());


            EndTable();
        }
    }
    ImGui::End();
}

void GUI::show_viewer_controls()
{
    if (CollapsingHeader("Viewer", opened))
    {
        auto& atoms{ viewer_.atoms() };

        auto view_mode{ magic_enum::enum_integer(atoms.view_mode()) };
        RadioButton("Elements", &view_mode, std::to_underlying(ViewMode::elements));
        SameLine();
        RadioButton("Coordination", &view_mode, std::to_underlying(ViewMode::coordination));

        RadioButton("ID", &view_mode, std::to_underlying(ViewMode::id));
        SameLine();
        RadioButton("Pristine", &view_mode, std::to_underlying(ViewMode::pristine));

        Separator();
        atoms.set(ViewMode{ view_mode });

        auto show_bulk{ atoms.show_bulk() };
        Checkbox("Axes", &show_axes_);
        SameLine();
        Checkbox("Bulk", &show_bulk);
        atoms.set_show_bulk(show_bulk);
        SameLine();
        Checkbox("Frame", &show_frame_);

        Separator();
        Text("Camera");
        SameLine();
        if (Button("-x"))
            viewer_.align_camera_to(-math::Vector<3>::unit_x());
        SameLine();
        if (Button("x"))
            viewer_.align_camera_to(math::Vector<3>::unit_x());
        SameLine();
        if (Button("-y"))
            viewer_.align_camera_to(-math::Vector<3>::unit_y());
        SameLine();
        if (Button("y"))
            viewer_.align_camera_to(math::Vector<3>::unit_y());
        SameLine();
        if (Button("-z"))
            viewer_.align_camera_to(-math::Vector<3>::unit_z());
        SameLine();
        if (Button("z"))
            viewer_.align_camera_to(math::Vector<3>::unit_z());
        Separator();

        if (BeginTable("Viewer", columns, table))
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

void GUI::show_lattice_stats(Geometry const& lattice)
{
    if (CollapsingHeader("Lattice", opened))
    {
        if (BeginTable("Lattice", columns, table))
        {
            TableSetupColumn({}, {}, left_width);
            TableSetupColumn({}, {}, right_width);

            TableNextColumn();
            Text("Lattice sites");
            TableNextColumn();
            Text(std::format(locale_, "{:L}", lattice.sites().size()).c_str());

            TableNextColumn();
            Text("Outer surface");
            TableNextColumn();
            Text(std::format("{:nm;.6g}", lattice.shape().surface_area()).c_str());

            TableNextColumn();
            Text("Total volume");
            TableNextColumn();
            Text(std::format("{:nm;.6g}", lattice.shape().volume()).c_str());

            TableNextColumn();
            Text("Periodic bound.");
            TableNextColumn();
            Text(magic_enum::enum_flags_name(lattice.periodic_boundaries(), ',').c_str());

            EndTable();
        }
        BeginDisabled(viewer_.bridge().task() != Task::pause);

        if (Button("Save Snapshot"))
        {
            // Define filter list
            const COMDLG_FILTERSPEC filters[] = {
                { L"XYZ Files (*.xyz)", L"*.xyz" },
                { L"All Files (*.*)", L"*.*" },
            };

            if (auto path_string{ viewer::dialog::show_save_file_dialog_windows(
                    L"Save Lattice",
                    L"lattice",
                    L"xyz",
                    filters,
                    (UINT)std::size(filters)) })
            {
                std::filesystem::path path{ *path_string };
                utility::file::write<utility::file::Type::xyz>(
                    path,
                    viewer_.bridge().displayed_configuration().to_xyz_file(viewer_.atoms().show_bulk()));
            }
        }
        EndDisabled();
    }
}
