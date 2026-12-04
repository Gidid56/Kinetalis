#pragma once
#include "lattice/lattice.h"
#include "simulation/random_engine.h"

#include <stdexcept>

namespace studies::dealloying::configurations
{
    using namespace lattice;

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

    inline Lattice
    internal_cavity(chemistry::Composition::Quantity x0 = 10, Length side = 30_nm)
    {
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
    inline Lattice thin_film(
        chemistry::Composition::Quantity x0 = 10,
        Length side = 60_nm,
        Length box_height = 90_nm,
        Length substrate_thickness = 7.5_nm,
        Indices surface_orientation = Indices::unit_z())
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

        lattice.set_fill_function([x0, substrate_thickness](
            Lattice& lattice, simulation::RandomEngine& rng) {
            chemistry::Composition alloy{ { Ag, 100 - x0 }, { Au, x0 } };
            lattice.set_label("Ag-Au thin film on Au substrate");
            lattice.fill(rng, alloy);

            // At +/-half_height each sheet extends one substrate thickness
            // into the simulation box, reproducing the archived layout.
            const auto half_height{ lattice.shape().parameters().z() / 2 };
            lattice.fill(none, shape::sheet(2 * substrate_thickness).move_by(math::Axis::z, half_height));
            lattice.fill(Au, shape::sheet(2 * substrate_thickness).move_by(math::Axis::z, -half_height));
        });
        return lattice;
    }

    // Free-standing spherical FCC alloy particle surrounded by vacant sites.
    inline Lattice nanoparticle(
        chemistry::Composition::Quantity x0,
        physics::quantity::Radius radius,
        Length padding = 1_nm)
    {
        if (x0 > 100)
            throw std::invalid_argument{ "Nanoparticle Au content must be between 0 and 100." };
        if (radius <= 0_nm or padding <= 0_nm)
            throw std::invalid_argument{ "Nanoparticle radius and padding must be positive." };

        using enum chemistry::Element;
        UnitCell unit_cell{ UnitCell::conventional<Bravais::cF>(chemistry::Atom{ Au }) };
        Lattice lattice{ unit_cell };
        const auto side{ 2 * (radius + padding) };
        lattice.scale_shape(Parameters{ side, side, side });
        lattice.set_periodic_boundaries(math::Axis::none);
        lattice.construct_sites();
        lattice.construct_neighbor_list();

        lattice.set_fill_function([x0, radius](Lattice& lattice, simulation::RandomEngine& rng) {
            chemistry::Composition alloy{ { Ag, 100 - x0 }, { Au, x0 } };
            lattice.set_label("Ag-Au nanoparticle");
            // Initialize the master alloy before clearing the exterior.
            lattice.fill(rng, alloy);
            lattice.fill(none, shape::sphere(radius), false);
        });
        return lattice;
    }

    inline Lattice
    spherical_geometry(Length box_side, physics::quantity::Radius radius, bool inverted)
    {
        Lattice lattice{ cube<Bravais::cF>(chemistry::Element::Au, box_side) };
        lattice.set_fill_function([radius, inverted](Lattice& lattice, simulation::RandomEngine& rng) {
            using enum chemistry::Element;
            lattice.set_label("nanopore");
            lattice.fill(inverted ? Au : none);
            if (radius > 0_nm)
                lattice.fill(
                    inverted ? none : Au,
                    shape::sphere(radius).move_by(rng.position(lattice.unit_cell())));
        });
        return lattice;
    }

    inline Lattice
    passivation_schematic(int dissolved_layers, int total_layers = 8, int noble_factor = 4)
    {
        Lattice lattice{ cube<Bravais::cF>(chemistry::Element::Au, 1.5_nm) };
        lattice.set_fill_function([=](Lattice& lattice, simulation::RandomEngine& rng) {
            lattice.set_label("passivation schematic");
            using enum chemistry::Element;

            auto layer{ lattice.shape() };
            layer.scale(math::Vector<3>{ 1.0, 1.0, 1.0 / total_layers });

            const auto full_z{ lattice.shape().vectors().z() };
            const auto layer_z{ layer.vectors().z() };
            layer.move_by((layer_z - full_z) / 2);

            const auto layer_sites{ lattice.sites().size() / total_layers };
            const auto noble_sites{ layer_sites / noble_factor };

            chemistry::Composition alloy{ { Au, noble_sites }, { Ag, layer_sites - noble_sites } };
            chemistry::Composition dealloyed{ { Au, dissolved_layers * noble_sites },
                { none, layer_sites - dissolved_layers * noble_sites } };

            for (int i = 0; i < total_layers; ++i)
            {
                if (i < total_layers - dissolved_layers)
                {
                    lattice.fill_exact(rng, alloy, layer);
                }
                else if (i == total_layers - dissolved_layers)
                {
                    lattice.fill_exact(rng, dealloyed, layer);
                }
                else
                {
                    lattice.fill(none, layer);
                }

                layer.move_by(layer_z);
            }
        });
        return lattice;
    }
}
