#pragma once
#include "concepts.h"
#include "observer.h"
#include "physics/equations/kinetics.h"
#include "simulation/analysis_plan.h"
#include "simulation/base.h"
#include "simulation/setup.h"

#include <cmath>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace metropolis
{
    template <IsModel Model_>
    class Simulation final : public simulation::Base
    {
    public:
        static constexpr auto algorithm{ simulation::Algorithm::metropolis };
        static constexpr std::string_view algorithm_name{ "Metropolis" };
        static constexpr std::string_view sampling_coordinate_name{ "attempt" };
        using Model = Model_;
        using EventObserver = metropolis::EventObserver<Model>;
        using Microstate = typename Model::Microstate;
        using Setup = simulation::Setup<Model>;
        using AnalysisPlan = simulation::AnalysisPlan<Simulation>;

        explicit Simulation(Setup const& setup, lattice::SharedGeometry geometry = {})
            : simulation::Base{ setup.seed },
              microstate_{ setup.create_microstate(rng_, std::move(geometry)) },
              model_{ setup.model },
              temperature_{ model_.temperature() }
        {
            if (microstate_.geometry().size() == 0)
                throw std::invalid_argument{
                    "Metropolis simulation requires a non-empty geometry."
                };

            temperature_.validate();

            if (temperature_ > physics::quantity::Temperature{})
                thermodynamic_beta_ = 1 / physics::equation::kinetics::thermal_energy(temperature_);
        }

        Microstate const& microstate() const noexcept { return microstate_; }
        Model const& model() const noexcept { return model_; }
        auto temperature() const { return temperature_; }

        simulation::Step sampling_step() const noexcept { return attempts(); }
        double sweeps() const noexcept
        {
            return static_cast<double>(attempts()) /
                   static_cast<double>(microstate_.geometry().size());
        }

    private:
        friend class simulation::Base;
        friend class simulation::RunGuard<Simulation>;

        bool evaluate(physics::quantity::Energy delta)
        {
            delta.validate();
            if (delta <= physics::quantity::Energy{})
                return true;
            if (temperature_ == physics::quantity::Temperature{})
                return false;
            if (not std::isfinite(thermodynamic_beta_.value()))
                return rng_.probability() < physics::equation::kinetics::boltzmann_factor(delta, temperature_);
            return rng_.probability() < physics::exp(-delta * thermodynamic_beta_);
        }

        void prepare_run(AnalysisPlan& plan)
        {
            observers_.clear();
            for (auto const& observer : plan)
                if (auto* events = dynamic_cast<EventObserver*>(observer.get()))
                    observers_.push_back(events);
        }

        void finish_run() noexcept
        {
            // Observer pointers are retained only for a single invocation of run().
            observers_.clear();
        }

        bool iterate()
        {
            const auto proposal{ model_.propose(microstate_, rng_) };
            const auto energy_change{ model_.energy_change(microstate_, proposal) };
            const bool accepted{ evaluate(energy_change) };
            if (accepted)
            {
                for (auto* observer : observers_)
                    observer->observe_accepted(microstate_, proposal, energy_change);
                model_.execute(microstate_, proposal);
            }
            record_attempt(accepted);
            return true;
        }

        Microstate microstate_;
        Model model_;
        std::vector<EventObserver*> observers_;

        physics::quantity::Temperature temperature_{};
        physics::quantity::InverseEnergy thermodynamic_beta_{};
    };
}
