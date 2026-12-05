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

    // Periodic spherical geometry: solid particle or, if inverted, a cavity.
    // A zero radius denotes an empty particle or a fully filled bulk lattice.
    lattice::Lattice nanoparticle(
        chemistry::Composition composition,
        physics::quantity::Radius radius,
        Length padding = 1_nm,
        bool inverted = false,
        bool randomize_center = false);

    lattice::Lattice
    passivation_schematic(int dissolved_layers, int total_layers = 8, int noble_factor = 4);
}
