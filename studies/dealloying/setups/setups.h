#pragma once
#include "dealloying/types.h"
#include "microstate/element/elements.h"
#include "chemistry/atom.h"
#include "dealloying/model.h"
#include <functional>
#include <numbers>
#include <optional>

namespace study::dealloying::setup
{
    using Elements = microstate::Elements<>;
    using FillFunction = std::function<void(Elements&, simulation::RNG&)>;

    inline constexpr lattice::UnitCell fcc_unit_cell()
    {
        constexpr auto radius{ chemistry::Atom{ chemistry::Element::Au }.display_radius() };
        return lattice::UnitCell::conventional<lattice::Bravais::cF>(
            physics::Ratio{ std::numbers::sqrt2 } * 2u * radius);
    }

    Setup internal_cavity(physics::Fraction x0 = 0.10, Length side = 30_nm);

    Setup thin_film(
        physics::Fraction x0 = 0.10,
        Length side = 60_nm,
        Length box_height = 90_nm,
        Length substrate_thickness = 7.5_nm,
        lattice::MillerIndices surface_orientation = lattice::MillerIndices::unit_z(),
        FillFunction composition_profile = {});

    // Periodic spherical geometry: solid particle or, if inverted, a cavity.
    // Radius and padding must be strictly positive.
    Setup nanoparticle(
        chemistry::Composition composition,
        lattice::Radius radius,
        Length padding = 1_nm,
        bool inverted = false,
        bool randomize_center = false);

    // Rods span the cubic periodic cell along z; the junction adds a rod along y.
    Setup nanorod(
        chemistry::Composition composition,
        lattice::Radius radius,
        Length padding = 1_nm);

    Setup nanorod_junction(
        chemistry::Composition composition,
        lattice::Radius radius,
        Length padding = 1_nm);

    // Spacing of successive atomic planes in the oriented FCC lattice.
    Length monolayer_spacing(lattice::MillerIndices surface_orientation);

    constexpr Length monolayer_boundary(Length spacing)
    {
        // Include the lower plane and exclude the upper plane under roundoff.
        return spacing * physics::Ratio{ 0.5 - 32 * math::default_relative_tolerance<double>() };
    }

    inline bool is_monolayer_site(auto const& site, Length spacing)
    {
        const auto z{ site.position().z() - physics::quantity::Position{} };
        const auto upper{ monolayer_boundary(spacing) };
        const auto lower{ upper - spacing };
        return z >= lower and z < upper;
    }

    Setup monolayer(
        chemistry::Composition composition,
        Length side = 200_nm,
        lattice::MillerIndices surface_orientation = { 1, 1, 1 });

    // Factories with explicitly configured kinetics.
    Setup internal_cavity(
        physics::Fraction x0,
        ElectricPotential potential,
        kmc::Temperature temperature = 300_K,
        Length side = 30_nm,
        std::optional<kinetics::CoordinationDependent::Modulation> modulation = {});

    Setup thin_film(
        physics::Fraction x0,
        ElectricPotential potential,
        kmc::Temperature temperature = 300_K,
        Length side = 60_nm,
        Length box_height = 90_nm,
        Length substrate_thickness = 7.5_nm,
        lattice::MillerIndices surface_orientation = lattice::MillerIndices::unit_z());

    Setup nanoparticle(
        physics::Fraction x0,
        ElectricPotential potential,
        kmc::Temperature temperature = 300_K,
        lattice::Radius radius = 18_nm,
        Length padding = 1_nm);
}
