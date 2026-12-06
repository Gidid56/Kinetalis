#pragma once
#include "linear_bond_breaking.h"
namespace studies::dealloying::kinetics
{
    class PowerLawBondEnergy : public LinearBondBreaking
    {
    public:
        static constexpr double diffusion_transition_state_coordination{ 2.0 };

        PowerLawBondEnergy();
        ActivationEnergy lattice_energy_barrier(Descriptor const&) const;
        kmc::Rate rate(Descriptor const&) const;
        std::string output_text(std::span<const event::Type> events = enum_values<event::Type>()) const;

    protected:
        static std::string binding_parameters_text();
        static EnergyDifference binding_energy(chemistry::Element, double coordination);
    };
}
