#pragma once
#include "kinetics.h"
#include "gas.h"
#include "kmc/model.h"
#include "kmc/simulation.h"
#include "simulation/setup.h"
#include "physics/constants.h"
#include "physics/equations/kinetics.h"

namespace study::catalysis
{
    // kmos first-model tutorial: independent adsorption sites on Pd(100).
    // delta_g is the adjustable effective free energy in the tutorial.
    class AdsorptionKinetics : public kmc::Kinetics,
        public CategoryClasses<process::Category::co_adsorption, process::Category::co_desorption>
    {
    public:
        using Descriptor = process::Category;
        using SlotKey = std::uint8_t;
        static constexpr auto classification{ kmc::Classification::source };
        static constexpr std::size_t invalidation_hops{ 0 };

        struct Parameters
        {
            kmc::Temperature temperature{};
            physics::quantity::Pressure pressure{};
            physics::quantity::Energy delta_g{};
            physics::quantity::Area area{};
        };

        AdsorptionKinetics();
        explicit AdsorptionKinetics(Parameters parameters) { set(parameters); }

        auto& set(this auto& self, Parameters parameters)
        {
            parameters.temperature.validate<physics::Domain::positive>();
            parameters.pressure.validate<physics::Domain::non_negative>();
            parameters.delta_g.validate();
            parameters.area.validate<physics::Domain::positive>();
            self.set_temperature(parameters.temperature);
            self.pressure_ = parameters.pressure;
            self.delta_g_ = parameters.delta_g;
            self.area_ = parameters.area;
            return self;
        }

        static constexpr auto molecular_mass{ co_mass };

        auto pressure() const noexcept { return pressure_; }
        auto delta_g() const noexcept { return delta_g_; }
        auto area() const noexcept { return area_; }

        kmc::Rate adsorption_rate() const
        {
            return physics::equation::kinetics::impingement_rate(
                pressure_, area_, molecular_mass, temperature());
        }

        kmc::Rate desorption_rate() const
        {
            if (pressure_ == 0_Pa)
                return {};
            return kmc::Rate{ adsorption_rate() * physics::equation::kinetics::boltzmann_factor(-delta_g_, temperature()) };
        }

        physics::Fraction equilibrium_coverage() const
        {
            return physics::equation::kinetics::equilibrium_occupation(delta_g_, temperature());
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
        physics::quantity::Pressure pressure_{};
        physics::quantity::Energy delta_g_{};
        physics::quantity::Area area_{};
    };

    namespace rate_law
    {
        inline constexpr AdsorptionKinetics::Parameters adsorption{
            .temperature = 600_K, .pressure = 1_bar, .delta_g = -0.5_eV,
            .area = physics::constant::square(350_pm)};
    }

    inline AdsorptionKinetics::AdsorptionKinetics() : AdsorptionKinetics{rate_law::adsorption} {}

    using AdsorptionProcesses = kmc::Processes<process::COAdsorption, process::CODesorption>;
    using AdsorptionModel = kmc::Model<Microstate, AdsorptionKinetics, AdsorptionProcesses>;
    using AdsorptionSimulation = kmc::Simulation<AdsorptionModel>;
    using AdsorptionSetup = simulation::Setup<AdsorptionModel>;
    using AdsorptionPlan = simulation::AnalysisPlan<AdsorptionSimulation>;
}
