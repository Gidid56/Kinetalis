#pragma once
#include "simulation/analysis_plan.h"
#include "simulation/setup.h"
#include "physics/format.h"
#include "physics/quantities.h"
#include "synchronization/sample_buffer.h"
#include <stop_token>
#include <unordered_map>
#include <format>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace viewer
{
    class SessionInterface
    {
    public:
        virtual ~SessionInterface() = default;
        virtual void run(std::stop_token) = 0;
        virtual bool completed() const noexcept = 0;
        virtual std::string_view algorithm_name() const noexcept { return {}; }
        SampleBuffer& samples() noexcept { return samples_; }

    protected:
        SampleBuffer samples_;
    };

    template <class Simulation_>
    class Session final : public SessionInterface
    {
    public:
        using Simulation = Simulation_;
        using Plan = simulation::AnalysisPlan<Simulation>;
        using Observer = simulation::Observer<Simulation>;

        Session(typename Simulation::Setup const& setup,
            simulation::PlanFactory<Simulation> const& factory)
            : Session(setup, factory, [](auto const&, auto&) {}) {}

        // Bind physical adapters before the analysis session becomes runnable.
        template <class Bind_>
        Session(typename Simulation::Setup const& setup,
            simulation::PlanFactory<Simulation> const& factory, Bind_&& bind)
            : Session(setup, factory({}), std::forward<Bind_>(bind)) {}

        std::string_view algorithm_name() const noexcept override
        {
            return Simulation::algorithm_name;
        }

        void run(std::stop_token token) override
        {
            try { simulation_.run(plan_, token); }
            catch (...) { failed_ = true; throw; }
            publish_progress(simulation_);
        }

        bool completed() const noexcept override
        {
            return failed_ or plan_.status() == Plan::Status::completed;
        }

    private:
        class ProgressObserver final : public Observer
        {
        public:
            explicit ProgressObserver(Session& session) : session_{ session } {}
            std::string_view name() const override { return "viewer_progress"; }
            void snapshot(Simulation const& sim) override { session_.publish_progress(sim); }
            void finalize(Simulation const& sim) override { session_.publish_progress(sim); }
        private:
            Session& session_;
        };

        void publish_progress(Simulation const& sim)
        {
            Progress result{ simulation::observable::Coordinates::capture(sim), {}, {}};
            if constexpr (Simulation::supports_rejection)
                result.rejection_fraction = sim.rejection_fraction().value();
            const auto count{ simulation::sampling_step(sim) };
            constexpr auto coordinate = simulation::sampling_step_name<Simulation>();
            if (count)
                result.properties.emplace_back("Performance",
                    std::format("{:.4g} ns/{}", 1.e9 * result.coordinates.runtime_seconds / count, coordinate));
            if constexpr (coordinate == "attempt")
                result.properties.emplace_back("Attempts", std::format("{}", sim.attempts()));
            if constexpr (requires { sim.temperature(); })
                result.properties.emplace_back("Temperature", std::format("{}", sim.temperature()));
            if constexpr (requires {
                { sim.kinetics().potential() } -> std::convertible_to<physics::quantity::ElectricPotential>;
            })
                result.properties.emplace_back("Applied potential", std::format("{:V}", sim.kinetics().potential()));
            samples_.publish(std::move(result));
        }

        template <class Bind_>
        Session(typename Simulation::Setup const& setup, Plan plan, Bind_&& bind)
            : simulation_{ create_simulation(setup, plan) }, plan_{ std::move(plan) }
        {
            std::invoke(std::forward<Bind_>(bind), std::as_const(simulation_), plan_);
            configure();
        }

        static Simulation create_simulation(typename Simulation::Setup const& setup, Plan const& plan)
        {
            // Non-lattice algorithms need no geometry preparation.
            if constexpr (requires { setup.create_geometry(plan.geometry_storage()); })
                return Simulation{setup, setup.create_geometry(
                    plan.geometry_storage() | lattice::geometry::Storage::positions)};
            else
                return Simulation{ setup };
        }

        void configure()
        {
            // Keep each scientific observer's configured resolution.
            plan_.template add<ProgressObserver>(*this)
                .set({ 100, 1.05 });
            for (auto const& observer : plan_)
                sources_.emplace(observer.get(), sources_.size());

            plan_.set_snapshot_consumer([this](Observer const& observer, Simulation const& sim) {
                simulation::Observables data;
                observer.describe(data);
                if (not data.empty())
                {
                    const auto source{ sources_.at(&observer) };
                    samples_.publish(ScientificSample{source,
                        std::string{ observer.name() }, simulation::observable::Coordinates::capture(sim),
                        std::move(data)});
                }
            });
            publish_progress(simulation_);
        }

        Simulation simulation_;
        Plan plan_;
        std::unordered_map<Observer const*, std::size_t> sources_;
        bool failed_{};
    };
}
