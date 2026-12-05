#pragma once
#include "lattice/lattice.h"
#include <numbers>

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

    // FCC(111) plane immediately above the Au support (one interplanar spacing).
    // Both geometry and project-local process predicates use this same interval.
    inline constexpr double monolayer_spacing{
        2 * chemistry::Atom{ chemistry::Element::Au }.display_radius().value() *
        std::numbers::sqrt2 / std::numbers::sqrt3
    };

    inline bool is_monolayer_site(lattice::Site const& site)
    {
        const auto z{ site.position().z().value() };
        constexpr auto tolerance{ lattice::epsilon::length.value() };
        return z >= -tolerance and z < monolayer_spacing - tolerance;
    }

    lattice::Lattice monolayer(chemistry::Composition composition, Length side = 200_nm);
}
