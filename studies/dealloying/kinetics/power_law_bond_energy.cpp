#include "pch.h"
#include "dealloying/kinetics/rate_law.h"
#include "power_law_bond_energy.h"
#include "physics/constants.h"

#include <algorithm>
#include <cmath>
#include <iterator>

using namespace physics::unit::literals;

using namespace kmc;
using study::dealloying::Event;
using study::dealloying::Coordination;
using chemistry::Element;
using namespace study::dealloying::kinetics;

namespace study::dealloying::kinetics::power_law_bond_energy
{
    using enum chemistry::Element;

    Energy dimer_bond_energy(Element element)
    {
        switch (element)
        {
            case Al: return 1.609_eV;
            case Ca: return 0.873_eV;
            case Ni: return 2.107_eV;
            case Cu: return 1.656_eV;
            case Sr: return 0.816_eV;
            case Rh: return 2.728_eV;
            case Pd: return 1.846_eV;
            case Ag: return 1.400_eV;
            case Yb: return 0.759_eV;
            case Ir: return 3.293_eV;
            case Pt: return 2.771_eV;
            case Au: return 1.808_eV;
            case Pb: return 0.963_eV;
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


ElectrochemicalInterface::Parameters study::dealloying::kinetics::rate_law::power_law_tst()
{
    // Preserve the v0.6.1 Ag9 dissolution rate at the same potential and
    // temperature. The diffusion transition state does not enter this calibration.
    using physics::constant::symbol::e;
    constexpr Coordination reference_coordination{ 9 };

    auto parameters{ rate_law::tst };
    const Energy old_barrier{ reference_coordination * rate_law::ideal_alloy.bond_energy };
    const Energy new_barrier{ power_law_bond_energy::dimer_bond_energy(Element::Ag) *
        std::pow(static_cast<double>(reference_coordination),
            power_law_bond_energy::coordination_exponent(Element::Ag)) };

    parameters.reference_potential +=
        (old_barrier - new_barrier) / (parameters.charge_transfer_coefficient * e);
    return parameters;
}

PowerLawBondEnergy::PowerLawBondEnergy()
{
    const auto parameters{ rate_law::power_law_tst() };
    set(parameters);
    set_potential(parameters.reference_potential);
}

physics::quantity::Energy PowerLawBondEnergy::binding_energy(Element element, double coordination)
{
    return power_law_bond_energy::dimer_bond_energy(element) *
           std::pow(coordination, power_law_bond_energy::coordination_exponent(element));
}

physics::quantity::Energy PowerLawBondEnergy::lattice_energy_barrier(Descriptor const& desc) const
{
    const Energy initial{ binding_energy(desc.element, static_cast<double>(desc.coordination)) };
    if (desc.event == Event::diffusion)
        return std::max<Energy>(Energy{},
            initial - binding_energy(desc.element, diffusion_transition_state_coordination));

    // Dissolution has a lattice-free transition state (n_TS = 0).
    return initial;
}

Rate PowerLawBondEnergy::rate(Descriptor const& desc) const
{
    return ElectrochemicalInterface::rate(
        desc.event, desc.element, lattice_energy_barrier(desc), modulation_ratio(desc));
}

std::string PowerLawBondEnergy::binding_settings()
{
    std::string text;
    for (auto const element : elements)
        std::format_to(std::back_inserter(text), "{}: coefficient = {:meV}; exponent = {}\n",
            element, power_law_bond_energy::dimer_bond_energy(element),
            power_law_bond_energy::coordination_exponent(element));
    return text;
}

std::string PowerLawBondEnergy::settings(std::span<const Event> events) const
{
    return std::format("Model = Power law bond energy\nDiffusion TS coordination = {}\n{}{}",
        diffusion_transition_state_coordination, binding_settings(),
        ElectrochemicalInterface::settings(events));
}
