#include "pch.h"

#include "core.h"

#include "gui.h"

#include "lattice/lattice.h"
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

    times_.clear();
    for (auto& history : phase_diameters_)
        history.clear();
    for (auto& history : phase_fractions_)
        history.clear();
    for (auto& history : event_fluxes_)
        history.clear();
}

void GUI::synchronize()
{
    viewer_.bridge().consume_gui(status_, pending_samples_);

    for (auto const& sample : pending_samples_)
    {
        if (sample.snapshot.time == Time{})
            continue;

        times_.emplace_back((sample.snapshot.time / 1_s).value());

        const auto missing{ std::numeric_limits<double>::quiet_NaN() };
        for (auto phase : output::Phases::active_phases)
        {
            phase_diameters_[phase].emplace_back(sample.phases_data
                ? (sample.phases_data->correlation_lengths.at(phase) / 1_nm).value() : missing);
            phase_fractions_[phase].emplace_back(sample.phases_data
                ? sample.phases_data->fractions.at(phase).value() : missing);
        }

        for (auto event : magic_enum::enum_values<kmc::event::Type>())
        {
            if (event == kmc::event::Type::none)
                continue;
            if (sample.event_flux_data and (*sample.event_flux_data)[event].value)
                event_fluxes_[event].emplace_back((*(*sample.event_flux_data)[event].value / 1_Hz).value());
            else
                event_fluxes_[event].emplace_back(missing);
        }
    }
    pending_samples_.clear();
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
    {
        show_kinetic_statistics();
        show_dealloying_analysis();
    }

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

        TableNextColumn();
        TextUnformatted("Regime");
        TableNextColumn();
        TextUnformatted(magic_enum::enum_flags_name(status_.reached_conditions, '\n').c_str());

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

            //TableNextColumn(); TextUnformatted("Potential");
            //TableNextColumn(); TextUnformatted(std::format("{:V;.6g}", status_.model.potential()).c_str());

            //TableNextColumn(); TextUnformatted("Concentration");
            //TableNextColumn(); TextUnformatted(std::format("{:mol/l;.6g}", status_.model.concentration()).c_str());

            EndTable();
        }
    }
}

void GUI::show_selection(lattice::Index index, Lattice const& lattice)
{
    auto const& site{ lattice.sites().at(index) };
    auto const state{ viewer_.bridge().state(index) };
    const auto paused{ viewer_.bridge().task() == Task::pause };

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

            if constexpr (element_specific_neighbors)
                if (paused)
                    for (auto element : lattice::active_elements)
                        Text("%s: %i", symbol(element).data(), site.coordination(element));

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

void GUI::show_dealloying_analysis()
{
    if (CollapsingHeader("Analysis", opened))
    {
        if (TreeNode("Event Fluxes"))
        {
            if (ImPlot::BeginPlot("Event Fluxes", {}))
            {
                ImPlot::SetupAxis(ImAxis_X1, "time (s)", ImPlotAxisFlags_AutoFit);
                ImPlot::SetupAxis(ImAxis_Y1, "rate (Hz)", ImPlotAxisFlags_AutoFit);
                ImPlot::SetupAxisScale(ImAxis_X1, ImPlotScale_Log10);
                ImPlot::SetupAxisScale(ImAxis_Y1, ImPlotScale_Log10);
                ImPlot::SetupLegend(ImPlotLocation_NorthWest);

                for (auto event : magic_enum::enum_values<kmc::event::Type>())
                {
                    auto const& flux{ event_fluxes_[event] };
                    if (event == kmc::event::Type::none or
                        std::ranges::none_of(flux, [](double value) { return std::isfinite(value); }))
                        continue;
                    const auto count{ std::min(times_.size(), flux.size()) };

                    if (count > 1)
                    {
                        ImPlot::PlotLine(
                            magic_enum::enum_name(event).data(),
                            times_.data() + 1,
                            flux.data() + 1,
                            static_cast<int>(count - 1));
                    }
                }
                ImPlot::EndPlot();
            }
            TreePop();
        }

        if (TreeNode("Phase fractions"))
        {
            if (ImPlot::BeginPlot("Phase fractions", {}))
            {
                ImPlot::SetupAxis(ImAxis_X1, "time (s)", ImPlotAxisFlags_AutoFit);
                ImPlot::SetupAxis(ImAxis_Y1, "fraction");
                ImPlot::SetupAxisLimits(ImAxis_Y1, 0, 1);
                ImPlot::SetupLegend(ImPlotLocation_NorthWest);

                for (auto phase : output::Phases::active_phases)
                {
                    auto const& fractions{ phase_fractions_[phase] };
                    const auto count{ std::min(times_.size(), fractions.size()) };
                    if (count == 0 or std::ranges::none_of(fractions, [](double value) { return std::isfinite(value); }))
                        continue;
                    ImPlot::PlotLine(
                        magic_enum::enum_name(phase).data(),
                        times_.data(),
                        fractions.data(),
                        static_cast<int>(count));
                }
                ImPlot::EndPlot();
            }
            TreePop();
        }

        if (TreeNode("Phase diameters"))
        {
            if (ImPlot::BeginPlot("Phase diameters", {}))
            {
                ImPlot::SetupAxis(ImAxis_X1, "time (s)", ImPlotAxisFlags_AutoFit);
                ImPlot::SetupAxis(ImAxis_Y1, "diameter (nm)", ImPlotAxisFlags_AutoFit);
                ImPlot::SetupAxisScale(ImAxis_X1, ImPlotScale_Log10);
                ImPlot::SetupAxisScale(ImAxis_Y1, ImPlotScale_Log10);
                ImPlot::SetupLegend(ImPlotLocation_NorthWest);

                for (auto phase : output::Phases::active_phases)
                {
                    auto const& diameters{ phase_diameters_[phase] };
                    const auto count{ std::min(times_.size(), diameters.size()) };
                    if (count == 0 or std::ranges::none_of(diameters, [](double value) { return std::isfinite(value); }))
                        continue;
                    ImPlot::PlotLine(
                        magic_enum::enum_name(phase).data(),
                        times_.data(),
                        diameters.data(),
                        static_cast<int>(count));
                }
                ImPlot::EndPlot();
            }
            TreePop();
        }
    }
}

void GUI::show_kinetic_statistics()
{
    if (CollapsingHeader("Kinetic statistics", opened))
    {
        constexpr auto max_coord{ 11 };
        constexpr auto width{ 0.25 };

        for (auto state : magic_enum::enum_values<kmc::event::Outcome>())
        {
            auto const& classes{ status_.kinetic_counts[state] };
            if (classes.empty())
                continue;

            auto title{ std::format("{} classes", magic_enum::enum_name(state)) };

            if (TreeNode(title.c_str()))
            {
                std::map<Element, std::vector<int>> count_map;

                for (auto& [descriptor, count] : classes)
                {
                    if (not count_map.contains(descriptor.element))
                        count_map[descriptor.element].resize(1 + max_coord);
                    count_map[descriptor.element][descriptor.coordination] += (int)count;
                }

                if (ImPlot::BeginPlot(title.c_str(), {}))
                {
                    ImPlot::SetupAxis(ImAxis_X1, "coordination");
                    ImPlot::SetupAxis(ImAxis_Y1, "frequency");

                    const double y_baseline = 1e-1;
                    ImPlot::SetupAxisLimits(ImAxis_Y1, y_baseline, 1e9, ImGuiCond_Always);
                    ImPlot::SetupAxisScale(ImAxis_Y1, ImPlotScale_Log10);
                    ImPlot::SetupAxisLimits(ImAxis_X1, -0.5, max_coord + 0.5, ImGuiCond_Always);
                    ImPlot::SetupAxisTicks(ImAxis_X1, 0, max_coord, 1 + max_coord);
                    ImPlot::SetupLegend(ImPlotLocation_NorthEast);

                    for (auto offset{ -width / 2 }; auto& [element, counts] : count_map)
                    {
                        ImPlot::PlotBars(
                            name(element).data(),
                            counts.data(),
                            (int)std::size(counts),
                            width,
                            offset);
                        offset += width;
                    }
                    ImPlot::EndPlot();
                }
                TreePop();
            }
        }
    }
}


void GUI::show_lattice_stats(Lattice const& lattice)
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
                    lattice.to_xyz_file(viewer_.atoms().show_bulk()));
            }
        }
        EndDisabled();
    }
}
