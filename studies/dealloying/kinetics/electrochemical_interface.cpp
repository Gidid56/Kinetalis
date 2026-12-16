#include "pch.h"
#include "dealloying/kinetics/parameters.h"
#include "electrochemical_interface.h"
#include "chemistry/atom.h"
#include "physics/equations/kinetics.h"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

using physics::Fraction;
using physics::Ratio;
using physics::quantity::Energy;

using namespace kmc;
using study::dealloying::Event;
using study::dealloying::Coordination;
using chemistry::Element;
using namespace study::dealloying::kinetics;

ElectrochemicalInterface::ElectrochemicalInterface()
    : potential_{ parameters::tst.reference_potential }, electrochemical_parameters_{ parameters::tst }
{}

void ElectrochemicalInterface::validate(Parameters const& parameters)
{
    parameters.solvation_energy.validate<physics::Domain::non_negative>();
    parameters.charge_transfer_coefficient.validate();
    for (auto const& prefactor : parameters.prefactors)
        if (prefactor)
            prefactor->validate();
}

namespace
{
    constexpr physics::quantity::MolarVolume fcc_molar_volume_from_radius(chemistry::atom::Radius radius)
    {
        auto lattice_constant{ radius * 2u * physics::constant::sqrt2 };
        auto atomic_volume{ math::cube(lattice_constant) / 4u };
        return atomic_volume * physics::constant::avogadro;
    }

    constexpr auto fcc_molar_volumes = [] {
        using Value = physics::quantity::MolarVolume;
        std::array<std::optional<Value>, std::to_underlying(Element::Og) + 1> values{};
        for (std::size_t i{1}; i < values.size(); ++i)
            if (const auto radius = chemistry::Atom{ static_cast<Element>(i) }.metallic_radius())
                values[i] = fcc_molar_volume_from_radius(*radius);
        return values;
    }();

    constexpr auto fcc_molar_volume(Element element)
    {
        const auto index{ std::to_underlying(element) };
        if (index >= fcc_molar_volumes.size() or not fcc_molar_volumes[index])
            throw std::invalid_argument{ "FCC molar volume requires a known metallic radius." };
        return *fcc_molar_volumes[index];
    }

    static_assert(fcc_molar_volume(Element::Ag).value() > 0);
    static_assert(fcc_molar_volume(Element::Au).value() > 0);
}

Fraction ElectrochemicalInterface::transmission_coefficient(Event type, Element element) const
{
    switch (type)
    {
        case Event::diffusion:
        case Event::dissolution: return 1;
        case Event::deposition:
            return physics::ensure<physics::Domain::unit_interval>((fcc_molar_volume(element) * concentration_).as<physics::Reference::ratio>());
        default: return 1;
    }
}

Energy ElectrochemicalInterface::activation_gibbs_energy(Event type, Energy lattice_barrier) const
{
    using physics::constant::symbol::e;
    const auto alpha{ electrochemical_parameters_.charge_transfer_coefficient };
    const auto E_0{ electrochemical_parameters_.reference_potential };
    const auto E{ potential_ };
    switch (type)
    {
        case Event::diffusion: return lattice_barrier;
        case Event::dissolution:
            return lattice_barrier - alpha * e * (E - E_0);
        case Event::deposition:
            // A deposition rate requires an explicitly positive solvation energy.
            electrochemical_parameters_.solvation_energy.validate<physics::Domain::positive>();
            return electrochemical_parameters_.solvation_energy + physics::complement(alpha) * e * (E - E_0);
        default: throw std::logic_error{ "Activation Gibbs energy is not defined for event." };
    }
}

Rate ElectrochemicalInterface::rate(Event type, Element element, Energy barrier,
                                     Ratio modulation) const
{
    using namespace physics::equation::kinetics;

    auto activation_energy{ activation_gibbs_energy(type, barrier) };
    if (electrochemical_parameters_.clamp_activation_energy)
        activation_energy = std::max<Energy>(Energy{}, activation_energy);

    const auto prefactor{ electrochemical_parameters_.prefactors.at(type).value_or(
        tst_attempt_frequency(temperature())) };
    if (prefactor == Rate{})
        return {};

    return transmission_coefficient(type, element) *
           (prefactor * boltzmann_factor(activation_energy, temperature())) * modulation;
}

std::string ElectrochemicalInterface::settings(std::span<const Event> events) const
{
    const bool deposition_enabled{
        std::ranges::find(events, Event::deposition) != events.end() };
    std::string text;
    std::format_to(std::back_inserter(text),
        "Temperature = {}\nPotential = {:V}\n", temperature(), potential_);
    if (deposition_enabled)
        std::format_to(std::back_inserter(text), "Concentration = {:mol/l}\n", concentration_);
    std::format_to(std::back_inserter(text),
        "Symmetry factor = {}\nReference potential = {:V}\n",
        electrochemical_parameters_.charge_transfer_coefficient, electrochemical_parameters_.reference_potential);
    if (deposition_enabled)
        std::format_to(std::back_inserter(text),
            "Solvation energy = {:meV}\n", electrochemical_parameters_.solvation_energy);
    std::format_to(std::back_inserter(text),
        "Clamp activation energy = {}\n", electrochemical_parameters_.clamp_activation_energy);
    for (auto const type : magic_enum::enum_values<Event>())
    {
        if (type == Event::none or std::ranges::find(events, type) == events.end())
            continue;

        std::format_to(std::back_inserter(text), "{} prefactor = ", magic_enum::enum_name(type));
        if (auto const prefactor{ electrochemical_parameters_.prefactors.at(type) })
            std::format_to(std::back_inserter(text), "{:Hz;.3g}\n", *prefactor);
        else
            text += "k_B T / h\n";
    }
    return text;
}
