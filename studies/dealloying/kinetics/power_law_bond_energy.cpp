#include "pch.h"
#include "power_law_bond_energy.h"
#include "physics/constants.h"

#include <algorithm>
#include <cmath>
#include <iterator>

using namespace kmc;
using chemistry::Element;
using namespace studies::dealloying::kinetics;

namespace studies::dealloying::kinetics::power_law_bond_energy
{
    using enum chemistry::Element;

    EnergyDifference dimer_bond_energy(Element element)
    {
        switch (element)
        {
            case Al: return (1.609_eV).to<EnergyDifference>();
            case Ca: return (0.873_eV).to<EnergyDifference>();
            case Ni: return (2.107_eV).to<EnergyDifference>();
            case Cu: return (1.656_eV).to<EnergyDifference>();
            case Sr: return (0.816_eV).to<EnergyDifference>();
            case Rh: return (2.728_eV).to<EnergyDifference>();
            case Pd: return (1.846_eV).to<EnergyDifference>();
            case Ag: return (1.400_eV).to<EnergyDifference>();
            case Yb: return (0.759_eV).to<EnergyDifference>();
            case Ir: return (3.293_eV).to<EnergyDifference>();
            case Pt: return (2.771_eV).to<EnergyDifference>();
            case Au: return (1.808_eV).to<EnergyDifference>();
            case Pb: return (0.963_eV).to<EnergyDifference>();
            default:
                throw std::logic_error{
                    std::format("dimer bond energy not defined for {}", symbol(element))
                };
        }
    }

    double coordination_exponent(Element element)
    {
        switch (element)
        {
            case Ag: return 0.32;
            case Cu: return 0.27;
            case Au: return 0.25;
            default:
                throw std::logic_error{
                    std::format("coordination exponent not defined for {}", symbol(element))
                };
        }
    }

}


PowerLawBondEnergy::PowerLawBondEnergy()
{
    // Preserve the v0.6.1 Ag9 dissolution rate at the same potential and
    // temperature. The diffusion transition state does not enter this calibration.
    using physics::constant::symbols::e;
    constexpr lattice::Coordination reference_coordination{ 9 };

    auto parameters{ ElectrochemicalInterface::constants() };
    const EnergyDifference old_barrier{ reference_coordination * (0.15_eV).to<EnergyDifference>() };
    const EnergyDifference new_barrier{ lattice_energy_barrier(
        { event::Type::dissolution, Element::Ag, reference_coordination }) };

    parameters.reference_potential +=
        (old_barrier - new_barrier) / (parameters.charge_transfer_coefficient * e);
    set_constants(parameters);
    set_potential(parameters.reference_potential);
}

EnergyDifference PowerLawBondEnergy::binding_energy(Element element, double coordination)
{
    return power_law_bond_energy::dimer_bond_energy(element) *
           std::pow(coordination, power_law_bond_energy::coordination_exponent(element));
}

ActivationEnergy PowerLawBondEnergy::lattice_energy_barrier(Descriptor const& desc) const
{
    const EnergyDifference initial{ binding_energy(desc.element, static_cast<double>(desc.coordination)) };
    if (desc.event == event::Type::diffusion)
        return std::max<EnergyDifference>((0_eV).to<EnergyDifference>(),
            initial - binding_energy(desc.element, diffusion_transition_state_coordination));

    // Dissolution has a lattice-free transition state (n_TS = 0).
    return initial;
}

Rate PowerLawBondEnergy::rate(Descriptor const& desc) const
{
    return ElectrochemicalInterface::rate(
        desc.event, desc.element, lattice_energy_barrier(desc), modulation_ratio(desc));
}

std::string PowerLawBondEnergy::binding_parameters_text()
{
    std::string text;
    for (auto const element : lattice::active_elements)
        std::format_to(std::back_inserter(text), "{}: coefficient = {:meV}; exponent = {}\n",
            element, power_law_bond_energy::dimer_bond_energy(element),
            power_law_bond_energy::coordination_exponent(element));
    return text;
}

std::string PowerLawBondEnergy::output_text(std::span<const event::Type> events) const
{
    return std::format("Model = Power law bond energy\nDiffusion TS coordination = {}\n{}{}",
        diffusion_transition_state_coordination, binding_parameters_text(),
        ElectrochemicalInterface::output_text(events));
}
