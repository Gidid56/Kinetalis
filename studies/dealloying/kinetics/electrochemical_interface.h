#pragma once
#include <string>
#include "dealloying/types.h"
#include "dealloying/event.h"
#include "microstate/element/elements.h"
#include "kmc/kinetics.h"
#include "kmc/event.h"

#include "utility/enums.h"
#include <optional>
#include <span>

namespace studies::dealloying::kinetics
{
    using namespace kmc;
    using namespace physics::unit::literals;

    class ElectrochemicalInterface : public kmc::Kinetics
    {
        using MolarConcentration = physics::quantity::MolarConcentration;

    public:
        static constexpr auto standard_concentration{ 1_mol / 1_l };
        struct Parameters
        {
            ElectricPotential reference_potential{ 0.535737863990985_V };
            Energy solvation_energy{ 0.75_eV };
            Fraction charge_transfer_coefficient{ 1 };
            bool clamp_activation_energy{ true };

            // An unspecified prefactor uses the TST attempt frequency k_B T / h.
            enums::array<Event, std::optional<Rate>> prefactors{};
        };

        static void validate(Parameters const&);

        auto& set_potential(this auto& self, ElectricPotential potential)
        {
            potential.validate();
            self.potential_ = potential;
            return self;
        }

        auto& set_concentration(this auto& self, MolarConcentration concentration)
        {
            concentration.validate();
            self.concentration_ = concentration;
            return self;
        }

        auto& set_electrochemical_parameters(this auto& self, Parameters parameters)
        {
            validate(parameters);
            self.ElectrochemicalInterface::electrochemical_parameters_ = parameters;
            return self;
        }

        void refresh_rates() {}
        std::string settings(std::span<const Event> events = magic_enum::enum_values<Event>()) const;

        auto potential() const { return potential_; }
        auto concentration() const { return concentration_; }
        auto& electrochemical_parameters() const { return electrochemical_parameters_; }

    protected:
        kmc::Rate rate(Event, chemistry::Element, Energy, Ratio = 1) const;

    private:
        Fraction transmission_coefficient(Event, chemistry::Element) const;
        Energy activation_gibbs_energy(Event, Energy) const;

        ElectricPotential potential_{ Parameters{}.reference_potential };
        MolarConcentration concentration_{ standard_concentration };
        Parameters electrochemical_parameters_{};
    };

    namespace rate_laws
    {
        inline constexpr ElectrochemicalInterface::Parameters tst{};

        inline constexpr auto erlebacher = [] {
            auto parameters{ tst };
            parameters.reference_potential = 0_V;
            parameters.clamp_activation_energy = false;
            parameters.prefactors[Event::diffusion] = 1e13_Hz;
            parameters.prefactors[Event::dissolution] = 1e4_Hz;
            // No historical deposition law is specified by this preset.
            return parameters;
        }();
    }
}
