#pragma once
#include "concepts.h"
#include "observer.h"
#include "simulation/base.h"
#include "simulation/setup.h"
#include "simulation/analysis_plan.h"
#include "physics/equations/kinetics.h"
#include <stdexcept>
#include <string_view>
#include <span>
#include <utility>
#include <vector>

namespace metropolis
{
    template <IsModel Model_>
    class Simulation final : public simulation::Base
    {
    public:
        static constexpr auto algorithm{ simulation::Algorithm::metropolis };
        static constexpr std::string_view algorithm_name{"Metropolis"};
        static constexpr std::string_view sampling_coordinate_name{"attempt"};
        using Model = Model_;
        using EventObserver = metropolis::EventObserver<Model>;
        using Microstate = typename Model::Microstate;
        using Setup = simulation::Setup<Model>;
        using AnalysisPlan = simulation::AnalysisPlan<Simulation>;

        explicit Simulation(Setup const& setup, lattice::SharedGeometry geometry = {})
            : simulation::Base{ setup.seed, setup.policy },
              microstate_{ setup.create_microstate(rng_, std::move(geometry)) },
              model_{ setup.model }
        {
            const auto t{ temperature() };
            t.template validate<physics::Domain::non_negative>();
            thermal_energy_ = physics::equations::kinetics::thermal_energy(t);
            if (thermal_energy_ > physics::quantity::Energy{})
            {
                const auto inverse{ 1.0 / thermal_energy_ };
                if (physics::isfinite(inverse))
                    inverse_thermal_energy_ = inverse;
            }
        }

        Microstate const& microstate() const noexcept { return microstate_; }
        Model const& model() const noexcept { return model_; }
        auto temperature() const { return model_.temperature(); }

        simulation::Step sampling_step() const noexcept { return attempts(); }
        double sweeps() const noexcept
        {
            return microstate_.geometry().size() == 0 ? 0. :
                static_cast<double>(attempts()) / static_cast<double>(microstate_.geometry().size());
        }

    private:
        friend class simulation::Base;

        bool accept(physics::quantity::Energy delta)
        {
            delta.validate();
            if (delta <= physics::quantity::Energy{})
                return true;
            if (thermal_energy_ == physics::quantity::Energy{})
                return false;
            // Fall back to division for extremely small positive thermal
            // energies whose reciprocal is not representable.
            if (inverse_thermal_energy_ == decltype(inverse_thermal_energy_){})
                return rng_.probability() <
                    physics::equations::kinetics::boltzmann_factor(delta, thermal_energy_);
            return rng_.probability() < physics::exp(-delta * inverse_thermal_energy_);
        }

        auto prepare_iteration(AnalysisPlan& plan)
        {
            std::vector<EventObserver*> observers;
            for (auto const& observer : plan)
                if (auto* events = dynamic_cast<EventObserver*>(observer.get()))
                    observers.push_back(events);
            return [this, observers = std::move(observers)] {
                return iterate(observers);
            };
        }

        bool iterate(std::span<EventObserver* const> observers)
        {
            if (microstate_.geometry().size() == 0)
                return false;
            const auto proposal{ model_.propose(microstate_, rng_) };
            const auto delta{ model_.energy_change(microstate_, proposal) };
            const bool accepted{ accept(delta) };
            if (accepted)
            {
                for (auto* observer : observers)
                    observer->observe_accepted(microstate_, proposal, delta);
                model_.execute(microstate_, proposal);
            }
            record_attempt(accepted);
            return true;
        }

        Microstate microstate_;
        Model model_;
        physics::quantity::Energy thermal_energy_{};
        decltype(1.0 / physics::quantity::Energy{}) inverse_thermal_energy_{};
    };
}
