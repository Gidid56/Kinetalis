#include "pch.h"
#include "dealloying/kinetics/parameters.h"
#include "composition_dependent.h"
#include "physics/constants.h"

#include <algorithm>

using namespace physics::unit::literals;

using namespace kmc;
using study::dealloying::Event;
using study::dealloying::Coordination;
using chemistry::Element;
using namespace study::dealloying::kinetics;

namespace study::dealloying::kinetics::composition_dependent
{
    using enum chemistry::Element;

    // Positive bond-breaking costs: tangent slopes of the EMT binding
    // energies at coordination six (see thesis, Sec. 1.3.1).
    Energy bond_energy(Element element)
    {
        switch (element)
        {
            case Cu: return 0.150_eV;
            case Ag: return 0.120_eV;
            case Au: return 0.150_eV;
            default:
                throw std::logic_error{
                    std::format("linear bond energy not defined for {}", symbol(element))
                };
        }
    }

    // Signed z=0 intercepts of the same EMT tangents. These cancel from
    // diffusion barriers, but not from lattice-to-solution dissolution.
    Energy zero_bond_energy(Element element)
    {
        switch (element)
        {
            case Ag: return -1.74_eV;
            case Cu: return -1.92_eV;
            case Au: return -2.31_eV;
            default:
                throw std::logic_error{
                    std::format("zero-bond energy not defined for {}", symbol(element))
                };
        }
    }

    Energy mixed_bond_correction(Element first, Element second)
    {
        switch (bond_pair(first, second))
        {
            case bond_pair(Ag, Au): return 0.016_eV;
            case bond_pair(Cu, Au): return 0.030_eV;
            case bond_pair(Cu, Ag): return -0.027_eV;
            default:
                throw std::logic_error{ std::format(
                    "mixed bond correction not defined for {} and {}",
                    symbol(first),
                    symbol(second)) };
        }
    }

    Energy bond_energy(Element first, Element second)
    {
        if (first == second)
            return bond_energy(first);

        return (bond_energy(first) + bond_energy(second)) / 2 +
               mixed_bond_correction(first, second);
    }
}


ElectrochemicalInterface::Parameters study::dealloying::kinetics::parameters::composition_dependent_tst()
{
    // Calibrate the all-Ag, ninefold coordinated dissolution rate to the
    // LinearBondBreaking v0.6.1 reference (0.15 eV per bond, alpha = 1).
    // The z=0 offset only changes the dissolution reference, not diffusion.
    using physics::constant::symbol::e;
    constexpr int coordination{ 9 };
    auto calibration{ parameters::tst };
    const auto old_barrier{ coordination * parameters::ideal_alloy.bond_energy };
    const auto new_barrier{ coordination * composition_dependent::bond_energy(Element::Ag) -
        composition_dependent::zero_bond_energy(Element::Ag) };
    calibration.reference_potential +=
        (old_barrier - new_barrier) / (calibration.charge_transfer_coefficient * e);
    return calibration;
}

CompositionDependent::CompositionDependent()
{
    const auto calibration{ parameters::composition_dependent_tst() };
    set(calibration);
    set_potential(calibration.reference_potential);
}

CompositionDependent::Descriptor CompositionDependent::classify(
    Event type,
    event::Location const& location,
    Microstate const& crystal) const
{
    auto const source{ crystal.site(location.source()) };
    Descriptor desc{ type, source.element(), source.coordination(), {} };

    unsigned total{};
    for (std::size_t i{}; i < elements.size(); ++i)
    {
        desc.element_neighbors[i] = source.coordination(elements[i]);
        total += desc.element_neighbors[i];
    }
    if (total != desc.coordination)
        throw std::invalid_argument{ "Unsupported species in kinetic environment." };

    return desc;
}

RateClassKey CompositionDependent::key(Descriptor const& desc)
{
    if (auto it{ keys_.find(desc) }; it != keys_.end()) return it->second;

    if (descriptors_.size() > std::numeric_limits<RateClassKey>::max())
        throw std::overflow_error{ "Increase RateClassKey size." };

    auto const key{ static_cast<RateClassKey>(descriptors_.size()) };
    keys_.emplace(desc, key);
    descriptors_.push_back(desc);
    return key;
}

physics::quantity::Energy CompositionDependent::lattice_energy_barrier(Descriptor const& desc) const
{
    // All bonds are broken at the transition state. For diffusion the
    // lattice-bound z=0 offset cancels; dissolution leaves the lattice and
    // additionally pays the cost of that offset.
    Energy barrier{};
    for (auto&& [element, count] :
        std::views::zip(elements, desc.element_neighbors))
        barrier += count * composition_dependent::bond_energy(desc.element, element);

    if (desc.event == Event::dissolution)
        barrier -= composition_dependent::zero_bond_energy(desc.element);

    return barrier;
}

Rate CompositionDependent::rate(Descriptor const& desc) const
{
    return ElectrochemicalInterface::rate(
        desc.event, desc.element, lattice_energy_barrier(desc));
}

std::string CompositionDependent::settings(std::span<const Event> events) const
{
    return std::format("Model = Composition-dependent linear EMT tangent (z = 6)\n{}",
        ElectrochemicalInterface::settings(events));
}
