#pragma once
#include <span>
#include <string>
#include "static_coordination.h"
namespace study::dealloying::kinetics
{
    class PowerLawBondEnergy : public StaticCoordination
    {
    public:
        static constexpr double diffusion_transition_state_coordination{ 2.0 };

        PowerLawBondEnergy();
        Energy lattice_energy_barrier(Descriptor const&) const;
        kmc::Rate rate(Descriptor const&) const;
        std::string settings(std::span<const Event> events = magic_enum::enum_values<Event>()) const;
    };

}
