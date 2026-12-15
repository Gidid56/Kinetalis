#include "pch.h"
#include "dealloying/kinetics/parameters.h"
#include "power_law_bond_energy.h"
#include "power_law_binding.h"
#include "physics/constants.h"


using namespace physics::unit::literals;

using namespace kmc;
using study::dealloying::Event;
using study::dealloying::Coordination;
using chemistry::Element;
using namespace study::dealloying::kinetics;

ElectrochemicalInterface::Parameters study::dealloying::kinetics::rate_law::power_law_tst()
{
    // Preserve the v0.6.1 Ag9 dissolution rate at the same potential and
    // temperature. The diffusion transition state does not enter this calibration.
    using physics::constant::symbol::e;
    constexpr Coordination reference_coordination{ 9 };

    auto parameters{ rate_law::tst };
    const Energy old_barrier{ reference_coordination * rate_law::ideal_alloy.bond_energy };
    const auto new_barrier{ power_law_binding::energy(Element::Ag, static_cast<double>(reference_coordination)) };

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
        desc.event, desc.element, lattice_energy_barrier(desc), modulation_ratio(desc));
}

std::string PowerLawBondEnergy::settings(std::span<const Event> events) const
{
    return std::format("Model = Power law bond energy\nDiffusion TS coordination = {}\n{}{}",
        diffusion_transition_state_coordination, power_law_binding::settings(elements),
        CoordinationDependent::settings(events));
}
