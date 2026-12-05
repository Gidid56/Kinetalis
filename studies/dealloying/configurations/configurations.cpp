#include "pch.h"
#include "configurations.h"
#include "simulation/random_engine.h"
#include <algorithm>
#include <stdexcept>

namespace studies::dealloying::configurations
{
    using namespace lattice;

    namespace
    {
        void validate_solid_composition(chemistry::Composition const& composition)
        {
            if (composition.total_quantity() == 0)
                throw std::invalid_argument{ "Solid composition must not be empty." };
            for (auto const& [element, quantity] : composition)
                if (quantity > 0 and std::ranges::find(active_elements, element) == active_elements.end())
                    throw std::invalid_argument{ "Solid composition contains an inactive element." };
        }

        template <Bravais bravais>
        Lattice cube(chemistry::Element element, Length side = {}, Indices surface_orientation = Indices::unit_z())
        {
            using enum math::Axis;
            UnitCell unit_cell{ UnitCell::conventional<bravais>(chemistry::Atom{ element }) };
            Parameters min_dimensions{ side, side, side };

            Lattice lattice{ unit_cell, surface_orientation };
            lattice.scale_shape(min_dimensions);
            lattice.set_periodic_boundaries(x | y | z);
            lattice.construct_sites();
            lattice.construct_neighbor_list();
            return lattice;
        }
    }

    Lattice
    internal_cavity(chemistry::Composition::Quantity x0, Length side)
    {
        if (x0 > 100)
            throw std::invalid_argument{ "Internal-cavity Au content must be between 0 and 100." };
        if (side <= 0_nm)
            throw std::invalid_argument{ "Internal-cavity box side must be positive." };

        Lattice lattice{ cube<Bravais::cF>(chemistry::Element::Au, side) };
        lattice.set_fill_function([x0](Lattice& lattice, simulation::RandomEngine& rng) {
            using enum chemistry::Element;
            chemistry::Composition composition{ { Ag, 100 - x0 }, { Au, x0 } };
            lattice.set_label("bulk with vacancy");
            lattice.fill(rng, composition);
            lattice.center_site().set_element(lattice, none);
        });
        return lattice;
    }

    // A freestanding Ag-Au film supported by a pure Au base layer, with an
    // unoccupied region above it. Adapted from the archived slab construction.
    //
    // Only x and y are periodic. The nominal box dimensions are rounded up
    // to whole supercell periods by Lattice::scale_shape(), so the layer
    // positions are calculated from the actual resulting box height.
    Lattice thin_film(
        chemistry::Composition::Quantity x0,
        Length side,
        Length box_height,
        Length substrate_thickness,
        Indices surface_orientation,
        lattice::FillFunction composition_profile)
    {
        if (x0 > 100)
            throw std::invalid_argument{ "Thin-film Au content must be between 0 and 100." };
        if (side <= 0_nm or box_height <= 0_nm or substrate_thickness <= 0_nm or
            2 * substrate_thickness >= box_height)
            throw std::invalid_argument{
                "Thin-film dimensions must be positive, with two surface layers "
                "fitting inside the box height." };

        using enum chemistry::Element;

        UnitCell unit_cell{
            UnitCell::conventional<Bravais::cF>(chemistry::Atom{ Au })
        };
        Lattice lattice{ unit_cell, surface_orientation };
        lattice.scale_shape(Parameters{ side, side, box_height });
        lattice.set_periodic_boundaries(math::Axis::x | math::Axis::y);
        lattice.construct_sites();
        lattice.construct_neighbor_list();

        lattice.set_fill_function([x0, substrate_thickness, composition_profile](
            Lattice& lattice, simulation::RandomEngine& rng) {
            chemistry::Composition alloy{ { Ag, 100 - x0 }, { Au, x0 } };
            lattice.set_label("Ag-Au thin film on Au substrate");
            lattice.fill(rng, alloy);
            if (composition_profile)
                composition_profile(lattice, rng);

            // At +/-half_height each sheet extends one substrate thickness
            // into the simulation box, reproducing the archived layout.
            const auto half_height{ lattice.shape().parameters().z() / 2 };
            lattice.fill(none, shape::sheet(2 * substrate_thickness).move_by(math::Axis::z, half_height));
            lattice.fill(Au, shape::sheet(2 * substrate_thickness).move_by(math::Axis::z, -half_height));
        });
        return lattice;
    }

    Lattice nanoparticle(
        chemistry::Composition composition,
        physics::quantity::Radius radius,
        Length padding,
        bool inverted,
        bool randomize_center)
    {
        using enum chemistry::Element;
        validate_solid_composition(composition);
        if (radius <= 0_nm or padding <= 0_nm)
            throw std::invalid_argument{ "Nanoparticle radius and padding must be positive." };

        Lattice lattice{ cube<Bravais::cF>(Au, 2 * (radius + padding)) };
        lattice.set_fill_function([=](Lattice& lattice, simulation::RandomEngine& rng) {
            lattice.set_label(inverted ? "nanopore" : "nanoparticle");

            // Pure phases need no random alloy sampling. In particular, the
            // pure-Au geometry scan retains its original random-center sequence.
            if (composition.size() == 1)
                lattice.fill(composition.begin()->first);
            else
                lattice.fill(rng, composition);

            auto sphere{ shape::sphere(radius) };
            if (randomize_center)
                sphere.move_by(rng.position(lattice.unit_cell()));

            // Remove the material inside the sphere for a pore, outside for a particle.
            lattice.fill(none, sphere, inverted);
        });
        return lattice;
    }

    namespace
    {
        Lattice cylindrical_geometry(chemistry::Composition composition,
            physics::quantity::Radius radius, Length padding, bool junction)
        {
            validate_solid_composition(composition);
            if (radius <= 0_nm or padding <= 0_nm)
                throw std::invalid_argument{ "Rod radius and padding must be positive." };

            Lattice lattice{ cube<Bravais::cF>(chemistry::Element::Au, 2 * (radius + padding)) };
            lattice.set_fill_function([=](Lattice& lattice, simulation::RandomEngine& rng) {
                lattice.set_label(junction ? "nanorod junction" : "nanorod");
                if (composition.size() == 1)
                    lattice.fill(composition.begin()->first);
                else
                    lattice.fill(rng, composition);

                // Use the actual box size rather than the archived metre-long cylinders.
                const auto axial_extent{ 2 * lattice.shape().parameters().z() };
                const auto rod{ shape::cylinder(radius, Length{ axial_extent.value() }) };
                if (not junction)
                {
                    lattice.fill(chemistry::Element::none, rod, false);
                    return;
                }

                auto transverse{ rod };
                transverse.rotate(math::Axis::x, 90_deg);
                for (auto& site : lattice.sites())
                    if (not rod.contains(site.position()) and not transverse.contains(site.position()))
                        site.set_element(lattice, chemistry::Element::none);
            });
            return lattice;
        }
    }

    Lattice nanorod(chemistry::Composition composition,
        physics::quantity::Radius radius, Length padding)
    {
        return cylindrical_geometry(composition, radius, padding, false);
    }

    Lattice nanorod_junction(chemistry::Composition composition,
        physics::quantity::Radius radius, Length padding)
    {
        return cylindrical_geometry(composition, radius, padding, true);
    }

    Lattice monolayer(chemistry::Composition::Quantity coverage,
        chemistry::Element substrate, chemistry::Element adsorbate, Length side)
    {
        using enum chemistry::Element;
        if (coverage > 100 or side <= 0_nm or
            not chemistry::element::is_valid(substrate) or not chemistry::element::is_valid(adsorbate))
            throw std::invalid_argument{ "Invalid monolayer composition or dimensions." };

        if constexpr (element_specific_neighbors)
            if (std::ranges::find(active_elements, substrate) == active_elements.end() or
                std::ranges::find(active_elements, adsorbate) == active_elements.end())
                throw std::invalid_argument{ "Monolayer elements must be configured for element-specific neighbors." };

        UnitCell cell{ UnitCell::conventional<Bravais::cF>(chemistry::Atom{ substrate }) };
        Lattice lattice{ cell, Indices{ 1, 1, 1 } };
        lattice.scale_shape(Parameters{ side, side, 1.2_nm });
        lattice.set_periodic_boundaries(math::Axis::x | math::Axis::y);
        lattice.construct_sites();
        lattice.construct_neighbor_list();

        lattice.set_fill_function([=](Lattice& lattice, simulation::RandomEngine& rng) {
            lattice.set_label("monolayer on substrate");
            lattice.fill(substrate);
            const chemistry::Composition layer{ { adsorbate, coverage }, { none, 100 - coverage } };
            lattice.fill(rng, layer, shape::sheet(0.25_nm).move_by(math::Axis::z, -0.12_nm));
            lattice.fill(none, shape::sheet(0.75_nm).move_by(math::Axis::z, 0.35_nm));
        });
        return lattice;
    }
}
