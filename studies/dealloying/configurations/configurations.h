#pragma once
#include "lattice/lattice.h"

namespace studies::dealloying::configurations
{
    lattice::Lattice
    internal_cavity(physics::Fraction x0 = physics::Fraction{ 0.10 }, Length side = 30_nm);

    lattice::Lattice thin_film(
        physics::Fraction x0 = physics::Fraction{ 0.10 },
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

    // Spacing of successive atomic planes in the oriented FCC lattice.
    double monolayer_spacing(lattice::Indices surface_orientation);

    inline bool is_monolayer_site(lattice::Site const& site, double spacing)
    {
        const auto z{ site.position().z().value() };
        constexpr auto tolerance{ lattice::epsilon::distance.value() };
        return z > -spacing/2 + tolerance and z <= spacing/2 + tolerance;
    }

    lattice::Lattice monolayer(
        chemistry::Composition composition,
        Length side = 200_nm,
        lattice::Indices surface_orientation = { 1, 1, 1 });
}
