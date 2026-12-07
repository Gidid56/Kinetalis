#pragma once
#include <string>
#include "dealloying/types.h"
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
        struct Constants
        {
            ElectricPotential reference_potential{ 0.535737863990985_V };
            Energy solvation_energy{ 0.75_eV };
            Fraction charge_transfer_coefficient{ 1 };
            bool clamp_activation_energy{ true };

            // An unspecified prefactor uses the TST attempt frequency k_B T / h.
            enums::array<event::Type, std::optional<Rate>> prefactors{};
        };

        static void validate(Constants const&);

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

        auto& set_constants(this auto& self, Constants constants)
        {
            validate(constants);
            self.ElectrochemicalInterface::constants_ = constants;
            return self;
        }

        void refresh_rates() {}
        std::string output_text(std::span<const event::Type> events = magic_enum::enum_values<event::Type>()) const;

        auto potential() const { return potential_; }
        auto concentration() const { return concentration_; }
        auto& constants() const { return constants_; }

    protected:
        kmc::Rate rate(kmc::event::Type, chemistry::Element, Energy, Ratio = 1) const;

    private:
        Fraction transmission_coefficient(kmc::event::Type, chemistry::Element) const;
        Energy activation_gibbs_energy(kmc::event::Type, Energy) const;

        ElectricPotential potential_{ Constants{}.reference_potential };
        MolarConcentration concentration_{ standard_concentration };
        Constants constants_{};
    };

    namespace rate_laws
    {
        inline constexpr ElectrochemicalInterface::Constants tst{};

        inline constexpr auto erlebacher = [] {
            auto constants{ tst };
            constants.reference_potential = 0_V;
            constants.clamp_activation_energy = false;
            constants.prefactors[event::Type::diffusion] = 1e13_Hz;
            constants.prefactors[event::Type::dissolution] = 1e4_Hz;
            // No historical deposition law is specified by this preset.
            return constants;
        }();
    }
}
