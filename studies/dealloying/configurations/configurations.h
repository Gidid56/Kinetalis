#pragma once
#include "dealloying/types.h"
#include "configuration/atomic/atomic.h"
#include "configuration/atomic/basis.h"
#include "configuration/initialization.h"

namespace studies::dealloying::configurations
{
    using Atomic = configuration::Atomic<>;
    using Initialization = configuration::Initialization<Atomic>;
    using FillFunction = std::function<void(Atomic&, simulation::RandomEngine&)>;

    inline constexpr lattice::UnitCell fcc_unit_cell()
    {
        return lattice::UnitCell::conventional<lattice::Bravais::cF>(
            configuration::atomic::cubic_parameter<lattice::Bravais::cF>(
                chemistry::Atom{ chemistry::Element::Au }));
    }

    Initialization internal_cavity(physics::Fraction x0 = 0.10, Length side = 30_nm);

    Initialization thin_film(
        physics::Fraction x0 = 0.10,
        Length side = 60_nm,
        Length box_height = 90_nm,
        Length substrate_thickness = 7.5_nm,
        lattice::Indices surface_orientation = lattice::Indices::unit_z(),
        FillFunction composition_profile = {});

    // Periodic spherical geometry: solid particle or, if inverted, a cavity.
    // Radius and padding must be strictly positive.
    Initialization nanoparticle(
        chemistry::Composition composition,
        lattice::Radius radius,
        Length padding = 1_nm,
        bool inverted = false,
        bool randomize_center = false);

    // Rods span the cubic periodic cell along z; the junction adds a rod along y.
    Initialization nanorod(
        chemistry::Composition composition,
        lattice::Radius radius,
        Length padding = 1_nm);

    Initialization nanorod_junction(
        chemistry::Composition composition,
        lattice::Radius radius,
        Length padding = 1_nm);

    // Spacing of successive atomic planes in the oriented FCC lattice.
    Length monolayer_spacing(lattice::Indices surface_orientation);

    constexpr Length monolayer_boundary(Length spacing)
    {
        // Bias both plane boundaries consistently to include the upper plane.
        return spacing / 2u + spacing * physics::Ratio{ 32 * math::default_relative_tolerance<double>() };
    }

    inline bool is_monolayer_site(auto const& site, Length spacing)
    {
        const auto z{ site.position().z() - physics::quantity::Position{} };
        const auto upper{ monolayer_boundary(spacing) };
        const auto lower{ upper - spacing };
        return z > lower and z <= upper;
    }

    Initialization monolayer(
        chemistry::Composition composition,
        Length side = 200_nm,
        lattice::Indices surface_orientation = { 1, 1, 1 });
}
