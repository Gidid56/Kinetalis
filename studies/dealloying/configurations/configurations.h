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
    // Radius and padding must be strictly positive.
    lattice::Lattice nanoparticle(
        chemistry::Composition composition,
        physics::quantity::Radius radius,
        Length padding = 1_nm,
        bool inverted = false,
        bool randomize_center = false);
}
