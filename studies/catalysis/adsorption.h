#pragma once
#include "kinetics.h"
#include "kmc/model.h"
#include "kmc/simulation.h"
#include "simulation/setup.h"
#include "physics/constants.h"
#include "physics/functions.h"

namespace studies::catalysis
{
    // kmos first-model tutorial: independent adsorption sites on Pd(100).
    // delta_g is the adjustable effective free energy in the tutorial.
    class AdsorptionKinetics : public kmc::Kinetics
    {
    public:
        using Descriptor = process::Category;
        using SlotKey = std::uint8_t;
        static constexpr auto classification{kmc::Classification::source};
        static constexpr std::size_t invalidation_hops{0};

        explicit AdsorptionKinetics(kmc::Temperature temperature = 600_K,
            physics::quantity::Pressure pressure = 1_bar,
            physics::quantity::Energy delta_g = -0.5_eV,
            physics::quantity::Area area = physics::constant::square(350_pm))
            : pressure_{pressure}, delta_g_{delta_g}, area_{area}
        {
            set_temperature(temperature);
            pressure_.validate<physics::Domain::non_negative>();
            delta_g_.validate();
            area_.validate<physics::Domain::positive>();
        }

        static constexpr auto molecular_mass{28.0101 * physics::constant::atomic_mass};

        auto pressure() const noexcept { return pressure_; }
        auto delta_g() const noexcept { return delta_g_; }
        auto area() const noexcept { return area_; }

        kmc::Rate adsorption_rate() const
        {
            using namespace physics::constant;
            const auto thermal_energy{k_B * temperature()};
            const auto pressure{physics::ensure<physics::Domain::non_negative>(pressure_)};
            return pressure * area_ / physics::sqrt(2u * pi * molecular_mass * thermal_energy);
        }

        kmc::Rate desorption_rate() const
        {
            if (pressure_ == 0_Pa) return {};
            return kmc::Rate{adsorption_rate() * physics::exp(delta_g_ / (physics::constant::k_B * temperature()))};
        }

        physics::Fraction equilibrium_coverage() const
        {
            const auto x{(delta_g_ / (physics::constant::k_B * temperature())).value()};
            // Stable logistic evaluation for either sign of the free energy.
            const auto e{std::exp(-std::abs(x))};
            return physics::Fraction{x >= 0 ? e / (1. + e) : 1. / (1. + e)};
        }

        Descriptor classify(auto const& process, Microstate::Site const&) const
        {
            return process.category;
        }
        kmc::RateClassKey key(Descriptor descriptor) const
        {
            // Two compact classes independent of the oxidation model's keys.
            switch (descriptor)
            {
                case Descriptor::co_adsorption: return 1;
                case Descriptor::co_desorption: return 2;
                default: throw std::invalid_argument{"Unknown adsorption process."};
            }
        }
        Descriptor descriptor(kmc::RateClassKey key) const
        {
            if (key == 1) return Descriptor::co_adsorption;
            if (key == 2) return Descriptor::co_desorption;
            throw std::invalid_argument{"Unknown adsorption class."};
        }
        std::size_t number_keys() const noexcept { return 3; }
        kmc::Rate rate(Descriptor descriptor) const
        {
            switch (descriptor)
            {
                case Descriptor::co_adsorption: return adsorption_rate();
                case Descriptor::co_desorption: return desorption_rate();
                default: throw std::invalid_argument{"Unknown adsorption process."};
            }
        }
        void refresh_rates() { refresh_classes([this](auto key) { return rate(descriptor(key)); }); }
        std::string settings() const
        {
            return std::format("Temperature = {}\nCO pressure = {}\nEffective adsorption free energy = {}\nSite area = {}\nCO adsorption rate = {}\nCO desorption rate = {}\n",
                temperature(), pressure_, delta_g_, area_, adsorption_rate(), desorption_rate());
        }

    private:
        physics::quantity::Pressure pressure_;
        physics::quantity::Energy delta_g_;
        physics::quantity::Area area_;
    };

    using AdsorptionProcesses = kmc::Processes<process::COAdsorption, process::CODesorption>;
    using AdsorptionModel = kmc::Model<Microstate, AdsorptionKinetics, AdsorptionProcesses>;
    using AdsorptionSimulation = kmc::Simulation<AdsorptionModel>;
    using AdsorptionSetup = simulation::Setup<AdsorptionModel>;
    using AdsorptionPlan = simulation::AnalysisPlan<AdsorptionSimulation>;
}
