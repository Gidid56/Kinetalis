#pragma once
#include "kinetics.h"
#include "gas.h"
#include "kmc/model.h"
#include "kmc/simulation.h"
#include "simulation/setup.h"
#include "physics/constants.h"
#include "physics/equations/kinetics.h"

namespace studies::catalysis
{
    // kmos first-model tutorial: independent adsorption sites on Pd(100).
    // delta_g is the adjustable effective free energy in the tutorial.
    class AdsorptionKinetics : public kmc::Kinetics,
        public CategoryClasses<process::Category::co_adsorption, process::Category::co_desorption>
    {
    public:
        static constexpr auto geometry_data{lattice::geometry::Data::none};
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

        static constexpr auto molecular_mass{co_mass};

        auto pressure() const noexcept { return pressure_; }
        auto delta_g() const noexcept { return delta_g_; }
        auto area() const noexcept { return area_; }

        kmc::Rate adsorption_rate() const
        {
            return physics::equations::kinetics::impingement_rate(
                pressure_, area_, molecular_mass, temperature());
        }

        kmc::Rate desorption_rate() const
        {
            if (pressure_ == 0_Pa) return {};
            return kmc::Rate{adsorption_rate() * physics::equations::kinetics::boltzmann_factor(-delta_g_, temperature())};
        }

        physics::Fraction equilibrium_coverage() const
        {
            return physics::equations::kinetics::equilibrium_occupation(delta_g_, temperature());
        }

        kmc::Rate rate(Descriptor descriptor) const
        {
            switch (descriptor)
            {
                case Descriptor::co_adsorption: return adsorption_rate();
                case Descriptor::co_desorption: return desorption_rate();
                default: throw std::invalid_argument{"Unknown adsorption process."};
            }
        }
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
