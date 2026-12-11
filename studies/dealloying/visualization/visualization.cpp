#include "pch.h"
#include "visualization.h"
#include "viewer/core.h"
#include "viewer/scene/point.h"
#include "dealloying/kinetics/gtc/geometry.h"

#include <algorithm>
#include <string>

using namespace studies::dealloying;
using namespace studies::dealloying::visualization;
using namespace physics::unit::literals;
using namespace ImGui;
using chemistry::Element;

namespace
{
    ImVec2 plot_size()
    {
        // Use the remaining width at the current tree indentation, not the default plot width.
        return { std::max(1.0f, GetContentRegionAvail().x), 13.0f * GetFontSize() };
    }

    template <class T>
    T& payload(std::any& value)
    {
        if (not value.has_value())
            value.emplace<T>();
        return std::any_cast<T&>(value);
    }
}

std::function<void(viewer::gui::Status&, viewer::gui::Sample*)>
Visualization::bind(AnalysisPlan& plan) const
{
    auto const* regime = plan.find<analysis::Regime>();
    auto const* statistics = plan.find<kmc::observers::KineticStatistics>();
    auto const* phases = plan.find<analysis::Phases>();
    auto const* flux = plan.find<analysis::EventFlux>();

    return [regime, statistics, phases, flux](viewer::gui::Status& status, viewer::gui::Sample* sample) {
        if (regime)
        {
            payload<StatusData>(status.extension).reached_conditions = regime->reached_conditions();
            if (sample)
            {
                auto& data{ payload<SampleData>(sample->extension) };
                data.phases_data = regime->phases().last_data();
                data.event_flux_data = regime->event_flux().last_data();
            }
        }
        if (statistics)
            payload<StatusData>(status.extension).kinetic_counts = statistics->counts();

        if (sample)
        {
            if (phases)
                payload<SampleData>(sample->extension).phases_data = phases->last_data();
            if (flux)
                payload<SampleData>(sample->extension).event_flux_data = flux->last_data();
        }
    };
}

void Visualization::synchronize(viewer::gui::Status const& status,
    std::span<viewer::gui::Sample const> samples)
{
    if (auto const* data{ std::any_cast<StatusData>(&status.extension) })
        status_ = *data;
    else
        status_ = {};

    for (auto const& sample : samples)
    {
        if (sample.snapshot.time == kmc::Time{})
            continue;

        times_.emplace_back((sample.snapshot.time / 1_s).value());

        auto const* data{ std::any_cast<SampleData>(&sample.extension) };
        const auto missing{ std::numeric_limits<double>::quiet_NaN() };
        for (auto phase : studies::dealloying::analysis::Phases::active_phases)
        {
            phase_correlation_lengths_[phase].emplace_back(data and data->phases_data
                ? (data->phases_data->correlation_lengths.at(phase) / 1_nm).value() : missing);
            phase_fractions_[phase].emplace_back(data and data->phases_data
                ? data->phases_data->fractions.at(phase).value() : missing);
        }

        for (auto event : magic_enum::enum_values<studies::dealloying::Event>())
        {
            if (event == studies::dealloying::Event::none)
                continue;
            if (data and data->event_flux_data and (*data->event_flux_data)[event].value)
                event_fluxes_[event].emplace_back((*(*data->event_flux_data)[event].value / 1_Hz).value());
            else
                event_fluxes_[event].emplace_back(missing);
        }
    }
}

void Visualization::show_status() const
{
    if (status_.reached_conditions)
    {
        TableNextRow();
        TableSetColumnIndex(0);
        PushTextWrapPos(GetCursorPosX() + std::max(1.0f, GetContentRegionAvail().x));
        TextUnformatted("Dealloying regime");
        PopTextWrapPos();

        TableSetColumnIndex(1);
        const auto conditions{ *status_.reached_conditions };
        const auto label{ conditions == analysis::Regime::Condition::none
            ? std::string{ "None" }
            : magic_enum::enum_flags_name(conditions, '\n') };
        PushTextWrapPos(GetCursorPosX() + std::max(1.0f, GetContentRegionAvail().x));
        TextUnformatted(label.c_str());
        PopTextWrapPos();
    }
}

void Visualization::draw() const
{
    show_dealloying_analysis();
    show_kinetic_statistics();
}

void Visualization::show_dealloying_analysis() const
{
    if (TreeNode("Event fluxes"))
    {
        if (ImPlot::BeginPlot("Event fluxes", plot_size(), ImPlotFlags_NoTitle))
        {
            ImPlot::SetupAxis(ImAxis_X1, "Physical time (s)", ImPlotAxisFlags_AutoFit);
            ImPlot::SetupAxis(ImAxis_Y1, "Rate (Hz)", ImPlotAxisFlags_AutoFit);
            ImPlot::SetupAxisScale(ImAxis_X1, ImPlotScale_Log10);
            ImPlot::SetupAxisScale(ImAxis_Y1, ImPlotScale_Log10);
            ImPlot::SetupLegend(ImPlotLocation_NorthWest);

            for (auto event : magic_enum::enum_values<studies::dealloying::Event>())
            {
                auto const& flux{ event_fluxes_[event] };
                if (event == studies::dealloying::Event::none or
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
        if (ImPlot::BeginPlot("Phase fractions", plot_size(), ImPlotFlags_NoTitle))
        {
            ImPlot::SetupAxis(ImAxis_X1, "Physical time (s)", ImPlotAxisFlags_AutoFit);
            ImPlot::SetupAxis(ImAxis_Y1, "Fraction");
            ImPlot::SetupAxisLimits(ImAxis_Y1, 0, 1);
            ImPlot::SetupLegend(ImPlotLocation_NorthWest);

            for (auto phase : studies::dealloying::analysis::Phases::active_phases)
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

    if (TreeNode("Phase correlation lengths"))
    {
        if (ImPlot::BeginPlot("Phase correlation lengths", plot_size(), ImPlotFlags_NoTitle))
        {
            ImPlot::SetupAxis(ImAxis_X1, "Physical time (s)", ImPlotAxisFlags_AutoFit);
            ImPlot::SetupAxis(ImAxis_Y1, "Correlation length (nm)", ImPlotAxisFlags_AutoFit);
            ImPlot::SetupAxisScale(ImAxis_X1, ImPlotScale_Log10);
            ImPlot::SetupAxisScale(ImAxis_Y1, ImPlotScale_Log10);
            ImPlot::SetupLegend(ImPlotLocation_NorthWest);

            for (auto phase : studies::dealloying::analysis::Phases::active_phases)
            {
                auto const& lengths{ phase_correlation_lengths_[phase] };
                const auto count{ std::min(times_.size(), lengths.size()) };
                if (count == 0 or std::ranges::none_of(lengths, [](double value) { return std::isfinite(value); }))
                    continue;
                ImPlot::PlotLine(
                    magic_enum::enum_name(phase).data(),
                    times_.data(),
                    lengths.data(),
                    static_cast<int>(count));
            }
            ImPlot::EndPlot();
        }
        TreePop();
    }
}

void Visualization::show_kinetic_statistics() const
{
    if (TreeNode("Kinetic statistics"))
    {
        constexpr auto max_coord{ 11 };
        constexpr auto width{ 0.25 };

        for (auto state : magic_enum::enum_values<kmc::event::Outcome>())
        {
            auto const& classes{ status_.kinetic_counts[state] };
            if (classes.empty())
                continue;

            auto const* title = state == kmc::event::Outcome::active ? "Active candidates"
                : state == kmc::event::Outcome::accepted ? "Accepted events" : "Rejected selections";

            if (TreeNode(title))
            {
                std::map<Element, std::vector<double>> count_map;

                for (auto& [descriptor, count] : classes)
                {
                    if (not count_map.contains(descriptor.element))
                        count_map[descriptor.element].resize(1 + max_coord);
                    count_map[descriptor.element][descriptor.coordination] += static_cast<double>(count);
                }

                if (ImPlot::BeginPlot(title, plot_size(), ImPlotFlags_NoTitle))
                {
                    ImPlot::SetupAxis(ImAxis_X1, "Coordination");
                    ImPlot::SetupAxis(ImAxis_Y1, "Count");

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
        TreePop();
    }
}


void Visualization::append_holograms(viewer::Atomic const& crystal,
    std::span<lattice::Index const> highlighted, std::vector<viewer::scene::Point>& points) const
{
    auto const& geometry{ crystal.geometry() };
    auto for_each_diffusion_cluster = [&](auto&& function) {
        for (auto source_index : highlighted)
        {
            auto source{ crystal.site(source_index) };
            if (not diffusion_.is_candidate(source))
                continue;

            for (auto destination : geometry.neighbors(source_index))
            {
                std::array<lattice::Index, 2> const cluster{ source_index, destination };
                const kmc::event::Location location{ cluster[0], cluster[1] };

                if (diffusion_.is_candidate(location, crystal) and not diffusion_.is_rejected(location, crystal))
                    std::invoke(function, cluster);
            }
        }
    };

    // Transition-state holograms first.
    for_each_diffusion_cluster([&](std::array<lattice::Index, 2> const& cluster) {
        for (auto const& position : studies::dealloying::kinetics::gtc::candidate_positions(cluster, crystal))
            points.emplace_back(position, viewer::scene::Point::State::transition);
    });

    // Final-site holograms follow.
    for_each_diffusion_cluster([&](std::array<lattice::Index, 2> const& cluster) {
        const auto position{ geometry.position(cluster[0]) +
            geometry.displacement(cluster[0], cluster[1]) };
        points.emplace_back(position, viewer::scene::Point::State::final);
    });
}
