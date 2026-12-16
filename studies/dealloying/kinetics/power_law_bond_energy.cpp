#include "pch.h"
#include "dealloying/kinetics/parameters.h"
#include "power_law_bond_energy.h"
#include "physics/constants.h"
#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <stdexcept>

using namespace physics::unit::literals;

using namespace kmc;
using study::dealloying::Event;
using study::dealloying::Coordination;
using chemistry::Element;
using namespace study::dealloying::kinetics;

ElectrochemicalInterface::Parameters study::dealloying::kinetics::parameters::power_law_tst()
{
    // Preserve the v0.6.1 Ag9 dissolution rate at the same potential and
    // temperature. The diffusion transition state does not enter this calibration.
    using physics::constant::symbol::e;
    constexpr Coordination reference_coordination{ 9 };

    auto calibration{ parameters::tst };
    const Energy old_barrier{ reference_coordination * parameters::ideal_alloy.bond_energy };
    const auto new_barrier{ power_law_binding::energy(Element::Ag, static_cast<double>(reference_coordination)) };

    calibration.reference_potential +=
        (old_barrier - new_barrier) / (calibration.charge_transfer_coefficient * e);
    return calibration;
}

PowerLawBondEnergy::PowerLawBondEnergy()
{
    const auto calibration{ parameters::power_law_tst() };
    set(calibration);
    set_potential(calibration.reference_potential);
}

physics::quantity::Energy PowerLawBondEnergy::lattice_energy_barrier(Descriptor const& desc) const
{
    if (desc.event == Event::diffusion)
        return power_law_binding::barrier(desc.element, static_cast<double>(desc.coordination),
            diffusion_transition_state_coordination);

    // Dissolution has a lattice-free transition state (n_TS = 0).
    return power_law_binding::energy(desc.element, static_cast<double>(desc.coordination));
}

Rate PowerLawBondEnergy::rate(Descriptor const& desc) const
{
    return ElectrochemicalInterface::rate(
        desc.event, desc.element, lattice_energy_barrier(desc), coordination::modulation_ratio(modulation_, desc));
}

std::string PowerLawBondEnergy::settings(std::span<const Event> events) const
{
    return std::format("Model = Power law bond energy\nDiffusion TS coordination = {}\n{}{}",
        diffusion_transition_state_coordination, power_law_binding::settings(elements),
        ElectrochemicalInterface::settings(events) + coordination::settings(modulation_, events));
}

namespace study::dealloying::kinetics::power_law_binding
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

physics::quantity::Energy power_law_binding::energy(Element element, double coordination)
{
    return power_law_binding::dimer_bond_energy(element) *
           std::pow(coordination, power_law_binding::coordination_exponent(element));
}

physics::quantity::Energy power_law_binding::barrier(Element element, double initial, double saddle)
{
    return std::max<Energy>(Energy{}, energy(element, initial) - energy(element, saddle));
}

std::string power_law_binding::settings(std::span<const Element> elements)
{
    std::string text;
    for (auto const element : elements)
        std::format_to(std::back_inserter(text), "{}: coefficient = {:meV}; exponent = {}\n",
            element, power_law_binding::dimer_bond_energy(element),
            power_law_binding::coordination_exponent(element));
    return text;
}
