#include "pch.h"
#include "electrochemical_interface.h"
#include "chemistry/atom.h"
#include "physics/equations/kinetics.h"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

using namespace kmc;
using chemistry::Element;
using namespace studies::dealloying::kinetics;

void ElectrochemicalInterface::ensure_range(MolarConcentration concentration)
{
    physics::validate_value<physics::Domain::non_negative,
        physics::NumericalRange::finite, std::invalid_argument>(
        concentration.value(), "Concentration must be non-negative and finite.");
}

void ElectrochemicalInterface::ensure_range(Constants const& constants)
{
    using physics::Domain;
    using physics::NumericalRange;
    using physics::validate_value;
    validate_value<Domain::positive, NumericalRange::finite, std::invalid_argument>(
        constants.solvation_energy.value(), "Solvation energy must be positive and finite.");
    validate_value<Domain::unit_interval, NumericalRange::finite, std::invalid_argument>(
        constants.charge_transfer_coefficient.value(), "Charge transfer coefficient must be finite and between 0 and 1.");
    for (auto const& prefactor : constants.prefactors)
        if (prefactor)
            validate_value<Domain::non_negative, NumericalRange::finite, std::invalid_argument>(
                prefactor->value(), "Rate prefactor must be finite and non-negative.");
}

namespace
{
    constexpr auto fcc_molar_volume_from_radius(physics::quantity::Length radius)
    {
        auto lattice_constant{ radius * 2_ratio * physics::constant::sqrt2 };
        auto atomic_volume{ math::cube(lattice_constant) / 4_ratio };
        return atomic_volume * physics::constant::avogadro;
    }

    constexpr auto fcc_molar_volumes = [] {
        using Value = decltype(fcc_molar_volume_from_radius(physics::quantity::Length{}));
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

Fraction ElectrochemicalInterface::transmission_coefficient(event::Type type, Element element) const
{
    switch (type)
    {
        case event::Type::diffusion:
        case event::Type::dissolution: return 1_fraction;
        case event::Type::deposition:
            return physics::ensure_unit_interval((fcc_molar_volume(element) * concentration_).to<physics::Reference::ratio>());
        default: return 1_fraction;
    }
}

ActivationEnergy ElectrochemicalInterface::activation_gibbs_energy(event::Type type, ActivationEnergy lattice_barrier) const
{
    using physics::constant::symbols::e;
    const auto alpha{ constants_.charge_transfer_coefficient };
    const auto E_0{ constants_.reference_potential };
    const auto E{ potential_ };
    switch (type)
    {
        case event::Type::diffusion: return lattice_barrier;
        case event::Type::dissolution:
            return lattice_barrier - alpha * e * (E - E_0);
        case event::Type::deposition:
            return constants_.solvation_energy + physics::complement(alpha) * e * (E - E_0);
        default: throw std::logic_error{ "Activation Gibbs energy is not defined for event." };
    }
}

Rate ElectrochemicalInterface::rate(event::Type type, Element element, ActivationEnergy barrier,
                                     Ratio modulation) const
{
    using namespace physics::equations::kinetics;

    auto activation_energy{ activation_gibbs_energy(type, barrier) };
    if (constants_.clamp_activation_energy)
        activation_energy = std::max<EnergyDifference>(EnergyDifference{}, activation_energy);

    const auto prefactor{ constants_.prefactors.at(type).value_or(
        tst_attempt_frequency(temperature())) };
    if (prefactor == Rate{})
        return {};

    return transmission_coefficient(type, element) *
           (prefactor * boltzmann_factor(activation_energy, temperature())) * modulation;
}

std::string ElectrochemicalInterface::output_text(std::span<const event::Type> events) const
{
    const bool deposition_enabled{
        std::ranges::find(events, event::Type::deposition) != events.end() };
    std::string text;
    std::format_to(std::back_inserter(text),
        "Temperature = {}\nPotential = {:V}\n", temperature(), potential_);
    if (deposition_enabled)
        std::format_to(std::back_inserter(text), "Concentration = {:mol/l}\n", concentration_);
    std::format_to(std::back_inserter(text),
        "Symmetry factor = {}\nReference potential = {:V}\n",
        constants_.charge_transfer_coefficient, constants_.reference_potential);
    if (deposition_enabled)
        std::format_to(std::back_inserter(text),
            "Solvation energy = {:meV}\n", constants_.solvation_energy);
    std::format_to(std::back_inserter(text),
        "Clamp activation energy = {}\n", constants_.clamp_activation_energy);
    for (auto const type : enum_values<event::Type>())
    {
        if (type == event::Type::none or std::ranges::find(events, type) == events.end())
            continue;

        std::format_to(std::back_inserter(text), "{} prefactor = ", enum_name(type));
        if (auto const prefactor{ constants_.prefactors.at(type) })
            std::format_to(std::back_inserter(text), "{:Hz;.3g}\n", *prefactor);
        else
            text += "k_B T / h\n";
    }
    return text;
}
