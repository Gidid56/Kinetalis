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
    class AdsorptionKinetics : public kmc::Kinetics
    {
    public:
        using Descriptor = kinetics::Descriptor;
        using SlotKey = std::uint8_t;
        static constexpr auto classification{ kmc::Classification::source };
        static constexpr std::size_t invalidation_hops{ 0 };

        template <class Process_>
        constexpr Descriptor classify(Process_ const& process, Microstate::Site const& source) const
        {
            return kinetics::classify(process, source.occupation());
        }

        template <class Process_>
        constexpr Descriptor classify(Process_ const& process, kmc::event::Location const& location,
            Microstate const& state) const
        {
            return kinetics::classify(process, state.occupation(location.source()));
        }

        static constexpr kmc::RateClassKey key(Descriptor d)
        {
            if (d.species == co)
            {
                if (d.category == process::Category::adsorption) return 1;
                if (d.category == process::Category::desorption) return 2;
            }
            throw std::invalid_argument{"Invalid CO adsorption descriptor."};
        }

        static constexpr Descriptor descriptor(kmc::RateClassKey key)
        {
            if (key == 1) return { process::Category::adsorption, co };
            if (key == 2) return { process::Category::desorption, co };
            throw std::invalid_argument{"Invalid CO adsorption class."};
        }

        static constexpr std::size_t number_keys() noexcept { return 3; }

        struct Parameters
        {
            kmc::Temperature temperature{};
            physics::quantity::Pressure pressure{};
            physics::quantity::Energy delta_g{};
            physics::quantity::Area area{};
        };

        AdsorptionKinetics();
        explicit AdsorptionKinetics(Parameters parameters);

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
            if (descriptor.species == co)
            {
                if (descriptor.category == process::Category::adsorption) return adsorption_rate();
                if (descriptor.category == process::Category::desorption) return desorption_rate();
            }
            throw std::invalid_argument{"Unknown adsorption process."};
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


    using AdsorptionProcesses = kmc::Processes<process::Adsorption<co>, process::Desorption<co>>;
    using AdsorptionModel = kmc::Model<Microstate, AdsorptionKinetics, AdsorptionProcesses>;
    using AdsorptionSimulation = kmc::Simulation<AdsorptionModel>;
    using AdsorptionSetup = simulation::Setup<AdsorptionModel>;
    using AdsorptionPlan = simulation::AnalysisPlan<AdsorptionSimulation>;
}
