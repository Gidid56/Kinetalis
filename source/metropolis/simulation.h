#pragma once
#include "concepts.h"
#include "observer.h"
#include "simulation/base.h"
#include "simulation/setup.h"
#include "simulation/analysis_plan.h"
#include "physics/equations/kinetics.h"
#include <cmath>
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
        static constexpr std::string_view algorithm_name{"Metropolis"};
        static constexpr std::string_view sampling_coordinate_name{"attempt"};
        using Model = Model_;
        using EventObserver = metropolis::EventObserver<Model>;
        using Microstate = typename Model::Microstate;
        using Setup = simulation::Setup<Model>;
        using AnalysisPlan = simulation::AnalysisPlan<Simulation>;

        explicit Simulation(Setup const& setup, lattice::GeometryCache* cache = nullptr)
            : simulation::Base{setup.seed},
              microstate_{setup.create_microstate(rng_, cache)},
              model_{setup.model}
        {
            const double t{temperature().value()};
            if (not std::isfinite(t) or t < 0.)
                throw std::invalid_argument{"Metropolis requires a finite, nonnegative temperature."};
            thermal_energy_ = physics::equations::kinetics::thermal_energy(temperature()).value();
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
            const double energy{delta.value()};
            if (not std::isfinite(energy))
                throw std::domain_error{"Nonfinite Metropolis energy difference."};
            if (energy <= 0.) return true;
            if (thermal_energy_ == 0.) return false;
            return rng_.probability().value() < std::exp(-energy / thermal_energy_);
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
            if (microstate_.geometry().size() == 0) return false;
            const auto proposal{model_.propose(microstate_, rng_)};
            const auto delta{model_.energy_change(microstate_, proposal)};
            const bool accepted{accept(delta)};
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
        double thermal_energy_{};
    };
}
