#pragma once
#include "dealloying/types.h"
#include "configuration/atomic/atomic.h"

namespace studies::dealloying::configurations
{
    using Atomic = configuration::Atomic<>;
    using FillFunction = std::function<void(Atomic&, simulation::RandomEngine&)>;

    Atomic
    internal_cavity(simulation::RandomEngine& rng, physics::Fraction x0 = 0.10, Length side = 30_nm);

    Atomic thin_film(simulation::RandomEngine& rng,
        physics::Fraction x0 = 0.10,
        Length side = 60_nm,
        Length box_height = 90_nm,
        Length substrate_thickness = 7.5_nm,
        lattice::Indices surface_orientation = lattice::Indices::unit_z(),
        FillFunction composition_profile = {});

    // Periodic spherical geometry: solid particle or, if inverted, a cavity.
    // Radius and padding must be strictly positive.
    Atomic nanoparticle(simulation::RandomEngine& rng,
        chemistry::Composition composition,
        lattice::Radius radius,
        Length padding = 1_nm,
        bool inverted = false,
        bool randomize_center = false);

    // Rods span the cubic periodic cell along z; the junction adds a rod along y.
    Atomic nanorod(simulation::RandomEngine& rng,
        chemistry::Composition composition,
        lattice::Radius radius,
        Length padding = 1_nm);

    Atomic nanorod_junction(simulation::RandomEngine& rng,
        chemistry::Composition composition,
        lattice::Radius radius,
        Length padding = 1_nm);

    // Spacing of successive atomic planes in the oriented FCC lattice.
    Length monolayer_spacing(lattice::Indices surface_orientation);

    inline bool is_monolayer_site(auto const& site, Length spacing)
    {
        const auto z{ site.position().z() - physics::quantity::Position{} };
        constexpr auto tolerance{ lattice::epsilon::distance };
        return z > -spacing / 2u + tolerance and z <= spacing / 2u + tolerance;
    }

    Atomic monolayer(simulation::RandomEngine& rng,
        chemistry::Composition composition,
        Length side = 200_nm,
        lattice::Indices surface_orientation = { 1, 1, 1 });
}
