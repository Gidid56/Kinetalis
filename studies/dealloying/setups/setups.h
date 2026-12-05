#pragma once
#include "dealloying/model.h"
#include <optional>

namespace studies::dealloying::setups
{
    Setup internal_cavity(
        chemistry::Composition::Quantity x0,
        ElectricPotential potential,
        kmc::Temperature temperature = 300_K,
        Length side = 30_nm,
        std::optional<kinetics::LinearBondBreaking::Modulation> modulation = {});

    Setup thin_film(
        chemistry::Composition::Quantity x0,
        ElectricPotential potential,
        kmc::Temperature temperature = 300_K,
        Length side = 60_nm,
        Length box_height = 90_nm,
        Length substrate_thickness = 7.5_nm,
        lattice::Indices surface_orientation = lattice::Indices::unit_z());

    Setup nanoparticle(
        chemistry::Composition::Quantity x0,
        ElectricPotential potential,
        physics::quantity::Radius radius,
        kmc::Temperature temperature = 300_K,
        Length padding = 1_nm);

    Setup spherical_geometry(physics::quantity::Radius radius, bool inverted);

    Setup passivation_schematic(int layer);
}
