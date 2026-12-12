#pragma once
#include "simulation/analysis_plan.h"
#include "simulation/setup.h"
#include "synchronization/sample_buffer.h"
#include <stop_token>
#include <unordered_map>
#include <format>
#include <memory>
#include <stdexcept>
#include <string_view>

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

    template <class SimulationT>
    class Session final : public SessionInterface
    {
    public:
        using SimulationType = SimulationT;
        using Plan = simulation::AnalysisPlan<SimulationT>;
        using Observer = simulation::Observer<SimulationT>;

        Session(typename SimulationT::SetupType const& setup,
            simulation::PlanFactory<SimulationT> const& factory)
            : simulation_{setup}, plan_{factory({})} {}

        std::string_view algorithm_name() const noexcept override
        {
            if constexpr (requires { std::string_view{SimulationT::algorithm_name}; })
                return SimulationT::algorithm_name;
            else return {};
        }

        SimulationT const& simulation() const noexcept { return simulation_; }
        Plan& plan() noexcept { return plan_; }

        void prepare()
        {
            if (prepared_) throw std::logic_error{"Viewer session already prepared."};
            prepared_ = true;
            // Keep each scientific observer's configured resolution.
            plan_.template add<ProgressObserver>(*this)
                .set_resolution({100, 1.05});
            std::size_t index{};
            for (auto const& observer : plan_)
                sources_.emplace(observer.get(), index++);
            plan_.set_snapshot_consumer([this](Observer const& observer, SimulationT const& sim) {
                simulation::Observables data;
                observer.describe(data);
                if (not data.empty())
                    samples_.publish(ScientificSample{sources_.at(&observer),
                        std::string{observer.name()}, simulation::SampleCoordinates::capture(sim),
                        std::move(data)});
            });
            publish_progress(simulation_);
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
            explicit ProgressObserver(Session& session) : session_{session} {}
            std::string_view name() const override { return "viewer_progress"; }
            bool observes_stopping() const override { return false; }
            void snapshot(SimulationT const& sim) override { session_.publish_progress(sim); }
            void finalize(SimulationT const& sim) override { session_.publish_progress(sim); }
        private:
            Session& session_;
        };

        void publish_progress(SimulationT const& sim)
        {
            Progress result{simulation::SampleCoordinates::capture(sim), sim.rejection_fraction().value(), {}};
            if constexpr (requires { sim.temperature(); })
                result.properties.emplace_back("Temperature", std::format("{}", sim.temperature()));
            samples_.publish(std::move(result));
        }

        SimulationT simulation_;
        Plan plan_;
        std::unordered_map<Observer const*, std::size_t> sources_;
        bool failed_{}, prepared_{};
    };
}
