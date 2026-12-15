#pragma once
#include <span>
#include <string>
#include "linear_bond_breaking.h"
namespace study::dealloying::kinetics
{
    class PowerLawBondEnergy : public LinearBondBreaking
    {
    public:
        static constexpr double diffusion_transition_state_coordination{ 2.0 };

        PowerLawBondEnergy();
        Energy lattice_energy_barrier(Descriptor const&) const;
        kmc::Rate rate(Descriptor const&) const;
        std::string settings(std::span<const Event> events = magic_enum::enum_values<Event>()) const;

    protected:
        static std::string binding_settings();
        static Energy binding_energy(chemistry::Element, double coordination);
    };

    namespace rate_law
    {
        ElectrochemicalInterface::Parameters power_law_tst();
    }
}
