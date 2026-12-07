#pragma once
#include "dealloying/model.h"
#include <optional>

namespace studies::dealloying::setups
{
    Setup internal_cavity(
        physics::Fraction x0,
        ElectricPotential potential,
        kmc::Temperature temperature = 300_K,
        Length side = 30_nm,
        std::optional<kinetics::LinearBondBreaking::Modulation> modulation = {});

    Setup thin_film(
        physics::Fraction x0,
        ElectricPotential potential,
        kmc::Temperature temperature = 300_K,
        Length side = 60_nm,
        Length box_height = 90_nm,
        physics::quantity::Thickness substrate_thickness = 7.5_nm,
        lattice::Indices surface_orientation = lattice::Indices::unit_z());

    Setup nanoparticle(
        physics::Fraction x0,
        ElectricPotential potential,
        kmc::Temperature temperature = 300_K,
        physics::quantity::Radius radius = 18_nm,
        Length padding = 1_nm);
}
