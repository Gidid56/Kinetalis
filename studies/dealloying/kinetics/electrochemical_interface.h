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

namespace study::dealloying::kinetics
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
            using Prefactors = enums::array<Event, std::optional<Rate>>;

            ElectricPotential reference_potential{};
            Energy solvation_energy{};
            Fraction charge_transfer_coefficient{};
            bool clamp_activation_energy{ true };

            // An unspecified prefactor uses the TST attempt frequency k_B T / h.
            Prefactors prefactors{};
        };

        ElectrochemicalInterface();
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

        auto& set(this auto& self, Parameters parameters)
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

        ElectricPotential potential_{};
        MolarConcentration concentration_{ standard_concentration };
        Parameters electrochemical_parameters_{};
    };

}
