#pragma once
#include "viewer/physical.h"
#include "viewer/microstate/atomic.h"
#include "viewer/microstate/atomic_replay.h"
#include "kmc/simulation.h"
#include "kmc/event.h"
#include "kmc/processes.h"
#include "chemistry/atom.h"
#include <algorithm>
#include <concepts>
#include <optional>
#include <type_traits>
#include <string_view>
#include <utility>
#include <vector>

namespace viewer::adapter
{
    struct AtomicOptions
    {
        bool physical{true};
        std::size_t trajectory_limit{1'000'000'000}; // zero disables replay
    };

    template <class Simulation_>
    class AtomicKMCObserver final : public ::kmc::Observer<Simulation_>
    {
    public:
        AtomicKMCObserver(atomic::View& view, atomic::Microstate const& state,
            atomic::Replay* replay)
            : view_{view}, state_{state}, replay_{replay} {}

        std::string_view name() const override { return "viewer_atomic"; }
        bool observes_snapshots() const override { return false; }
        bool observes_selected() const override { return replay_ != nullptr; }
        bool observes_rejected_selection() const override { return false; }
        bool observes_processed() const override { return true; }

        void observe_selected(::kmc::event::Record const& record) override
        {
            if (replay_ and record.outcome == ::kmc::event::Outcome::accepted)
                replay_->before(record.sites(), moves(record));
        }

        void observe_processed(::kmc::event::Record const& record) override
        {
            if (replay_) replay_->after();
            view_.publish_sites(record.sites(), moves(record), state_);
        }

    private:
        // Atomic KMC currently interprets distinct source/target sites as a move.
        static bool moves(::kmc::event::Record const& record)
        {
            auto const sites{record.sites()};
            return sites.size() == 2 and sites[0] != sites[1];
        }

        atomic::View& view_;
        atomic::Microstate const& state_;
        atomic::Replay* replay_;
    };

    // Enumerate the actual model's eligible events on the displayed state.
    // The callback is evaluated only while paused, including paused replay.
    template <class Model_>
    atomic::Overlay candidate_overlay(Model_ const& model)
    {
        return [&model](atomic::Microstate const& state,
            std::span<lattice::Index const> highlighted,
            std::vector<rendering::Sphere>& points,
            std::vector<rendering::Line>& lines) {
            using namespace physics::unit::literals;
            auto const& geometry{state.geometry()};
            for (auto index : highlighted)
            {
                std::vector<lattice::Index> endpoints;
                auto const source{state.site(index)};
                const auto element{source.element()};
                const float radius{element == chemistry::Element::none
                    ? .06f : static_cast<float>((chemistry::Atom{element}.display_radius() / 1_nm).value())};
                std::optional<lattice::Neighborhood> neighbors;
                model.processes().for_each([&](auto const& process, auto, auto) {
                    using Process = std::remove_cvref_t<decltype(process)>;
                    if (not process.is_candidate(source)) return;
                    std::size_t count{Process::slot_count};
                    if constexpr (Process::slot_layout == ::kmc::SlotLayout::neighbor)
                    {
                        if (not neighbors)
                            neighbors = geometry.neighbors(index);
                        count = std::min(count, neighbors->size());
                    }
                    for (::kmc::SlotId slot{}; slot < count; ++slot)
                    {
                        if (not ::kmc::is_slot_candidate(process, source, slot)) continue;
                        const auto location = [&] {
                            if constexpr (Process::slot_layout == ::kmc::SlotLayout::neighbor)
                                return ::kmc::slot_location<Process>(index, slot, *neighbors);
                            else
                                return ::kmc::slot_location<Process>(index, slot);
                        }();
                        if (not ::kmc::is_location_candidate(process, location, state) or
                            ::kmc::is_rejected(process, location, state)) continue;

                        const Color4 endpoint_color{to_magnum(utility::color::lightSteelBlue), .75f};
                        for (auto target : location.sites())
                        {
                            if (std::ranges::contains(endpoints, target)) continue;
                            endpoints.push_back(target);
                            const auto position{source.position() + geometry.displacement(index, target)};
                            points.push_back({to_magnum(position), radius, endpoint_color, 0});
                        }

                        auto draw_paths = [&](auto const& paths) {
                            const Color4 path_color{to_magnum(utility::color::lightSalmon), 1.f};
                            for (auto const& path : paths)
                                for (std::size_t i{1}; i < path.size(); ++i)
                                    lines.push_back({to_magnum(path[i-1]), to_magnum(path[i]), path_color});
                        };
                        if constexpr (requires { process.transition_paths(location, state, model.kinetics()); })
                            draw_paths(process.transition_paths(location, state, model.kinetics()));
                        else if constexpr (requires { process.transition_paths(location, state); })
                            draw_paths(process.transition_paths(location, state));
                    }
                });
            }
        };
    }

    template <class Simulation_>
    std::unique_ptr<PhysicalView> connect_atomic(Simulation_ const& sim,
        simulation::AnalysisPlan<Simulation_>& plan, AtomicOptions options = {})
    {
        static_assert(std::same_as<typename Simulation_::Microstate, atomic::Microstate>);
        if (not options.physical) return {};
        auto const& state = sim.microstate();
        auto view = std::make_unique<atomic::View>(state, candidate_overlay(sim.model()));
        auto* replay = options.trajectory_limit ? &view->enable_replay(options.trajectory_limit) : nullptr;
        plan.template add<AtomicKMCObserver>(*view, state, replay);
        return view;
    }
}

namespace viewer
{
    template <class Model_>
    requires std::same_as<typename Model_::Microstate, atomic::Microstate>
    struct SimulationVisualization<::kmc::Simulation<Model_>>
    {
        using Simulation = ::kmc::Simulation<Model_>;
        using Options = adapter::AtomicOptions;

        static std::unique_ptr<PhysicalView> connect(Simulation const& sim,
            typename Simulation::AnalysisPlan& plan, Options options)
        {
            return adapter::connect_atomic(sim, plan, std::move(options));
        }
    };
}
