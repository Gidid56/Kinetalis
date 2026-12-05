#pragma once
#include "lattice/lattice.h"

namespace studies::dealloying::configurations
{
    lattice::Lattice
    internal_cavity(chemistry::Composition::Quantity x0 = 10, Length side = 30_nm);

    lattice::Lattice thin_film(
        chemistry::Composition::Quantity x0 = 10,
        Length side = 60_nm,
        Length box_height = 90_nm,
        Length substrate_thickness = 7.5_nm,
        lattice::Indices surface_orientation = lattice::Indices::unit_z());

    lattice::Lattice nanoparticle(
        chemistry::Composition::Quantity x0,
        physics::quantity::Radius radius,
        Length padding = 1_nm);

    lattice::Lattice
    spherical_geometry(Length box_side, physics::quantity::Radius radius, bool inverted);

    lattice::Lattice
    passivation_schematic(int dissolved_layers, int total_layers = 8, int noble_factor = 4);
}
