#pragma once
#include "coordination_dependent.h"

namespace study::dealloying::kinetics
{
    class LinearBondBreaking : public CoordinationDependent
    {
    public:
        using CoordinationDependent::set;

        struct Parameters { Energy bond_energy{}; };

        LinearBondBreaking();

        auto& set(this auto& self, Parameters parameters)
        {
            return self.set_bond_energy(parameters.bond_energy);
        }

        auto& set_bond_energy(this auto& self, Energy energy)
        {
            energy.validate();
            self.bond_parameters_.bond_energy = energy;
            return self;
        }

        auto bond_parameters() const { return bond_parameters_; }
        std::string settings(std::span<const Event> events = magic_enum::enum_values<Event>()) const;
        kmc::Rate rate(Descriptor const&) const;

    protected:
        Energy lattice_energy_barrier(Descriptor const&) const;

    private:
        Parameters bond_parameters_{};
    };
}
