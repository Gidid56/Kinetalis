#include "pch.h"
#include "dealloying/kinetics/parameters.h"

#include "linear_bond_breaking.h"

using physics::Ratio;
using physics::quantity::Energy;

using namespace kmc;
using study::dealloying::Event;
using study::dealloying::Coordination;
using chemistry::Element;
using namespace study::dealloying::kinetics;

LinearBondBreaking::LinearBondBreaking() : bond_parameters_{ parameters::ideal_alloy } {}

Energy LinearBondBreaking::lattice_energy_barrier(Descriptor const& desc) const
{
    return bond_parameters_.bond_energy * desc.coordination;
}

Rate LinearBondBreaking::rate(Descriptor const& desc) const
{
    return ElectrochemicalInterface::rate(
        desc.event, desc.element, lattice_energy_barrier(desc), coordination::modulation_ratio(modulation_, desc));
}

std::string LinearBondBreaking::settings(std::span<const Event> events) const
{
    return std::format(
        "Model = Linear bond breaking\nBond energy = {:meV}\n{}",
        bond_parameters_.bond_energy, ElectrochemicalInterface::settings(events) + coordination::settings(modulation_, events));
}
