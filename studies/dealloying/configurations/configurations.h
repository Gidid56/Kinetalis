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
        lattice::Indices surface_orientation = lattice::Indices::unit_z(),
        lattice::FillFunction composition_profile = {});

    // Periodic spherical geometry: solid particle or, if inverted, a cavity.
    // Radius and padding must be strictly positive.
    lattice::Lattice nanoparticle(
        chemistry::Composition composition,
        physics::quantity::Radius radius,
        Length padding = 1_nm,
        bool inverted = false,
        bool randomize_center = false);

    // Rods span the cubic periodic cell along z; the junction adds a rod along y.
    lattice::Lattice nanorod(
        chemistry::Composition composition,
        physics::quantity::Radius radius,
        Length padding = 1_nm);

    lattice::Lattice nanorod_junction(
        chemistry::Composition composition,
        physics::quantity::Radius radius,
        Length padding = 1_nm);

    // Geometry only: archived FCC(111) adsorbate configuration.
    // Use the monolayer project's immobile-substrate, in-plane diffusion model.
    lattice::Lattice monolayer(
        chemistry::Composition::Quantity coverage,
        chemistry::Element substrate = chemistry::Element::Pt,
        chemistry::Element adsorbate = chemistry::Element::Au,
        Length side = 200_nm);
}
