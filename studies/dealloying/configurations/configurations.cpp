#include "pch.h"
#include <limits>
#include "configurations.h"
#include "simulation/random_engine.h"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>

namespace studies::dealloying::configurations
{
    using namespace lattice;

    namespace
    {
        void validate_solid_composition(chemistry::Composition const& composition)
        {
            if (std::abs(composition.solid_fraction().value() - 1.0) > 16 * std::numeric_limits<double>::epsilon())
                throw std::invalid_argument{ "Solid composition must be fully occupied." };
            for (auto const& [element, quantity] : composition)
                if (quantity > 0 and std::ranges::find(active_elements, element) == active_elements.end())
                    throw std::invalid_argument{ "Solid composition contains an inactive element." };
        }

        template <Bravais bravais>
        Lattice cube(chemistry::Element element, Length side = {}, Indices surface_orientation = Indices::unit_z())
        {
            using enum math::Axis;
            UnitCell unit_cell{ UnitCell::conventional<bravais>(chemistry::Atom{ element }) };
            Parameters min_dimensions = Parameters::all(side.to<Distance>());

            Lattice lattice{ unit_cell, surface_orientation };
            lattice.scale_shape(min_dimensions);
            lattice.set_periodic_boundaries(x | y | z);
            lattice.construct_sites();
            lattice.construct_neighbor_list();
            return lattice;
        }
    }

    Lattice
    internal_cavity(physics::Fraction x0, Length side)
    {
        physics::validate_value<physics::Domain::unit_interval,
            physics::NumericalRange::finite, std::invalid_argument>(
            x0.value(), "Internal-cavity Au content must be between 0 and 1.");
        if (side <= 0_nm)
            throw std::invalid_argument{ "Internal-cavity box side must be positive." };

        Lattice lattice{ cube<Bravais::cF>(chemistry::Element::Au, side) };
        lattice.set_fill_function([x0](Lattice& lattice, simulation::RandomEngine& rng) {
            using enum chemistry::Element;
            chemistry::Composition composition{ { Ag, physics::complement(x0) }, { Au, x0 } };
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
        physics::Fraction x0,
        Length side,
        Length box_height,
        Length substrate_thickness,
        Indices surface_orientation,
        lattice::FillFunction composition_profile)
    {
        physics::validate_value<physics::Domain::unit_interval,
            physics::NumericalRange::finite, std::invalid_argument>(
            x0.value(), "Thin-film Au content must be between 0 and 1.");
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
        lattice.scale_shape(Parameters{ side.to<Distance>(), side.to<Distance>(), box_height.to<Distance>() });
        lattice.set_periodic_boundaries(math::Axis::x | math::Axis::y);
        lattice.construct_sites();
        lattice.construct_neighbor_list();

        lattice.set_fill_function([x0, substrate_thickness, composition_profile](
            Lattice& lattice, simulation::RandomEngine& rng) {
            chemistry::Composition alloy{ { Ag, physics::complement(x0) }, { Au, x0 } };
            lattice.set_label("Ag-Au thin film on Au substrate");
            lattice.fill(rng, alloy);
            if (composition_profile)
                composition_profile(lattice, rng);

            // At +/-half_height each sheet extends one substrate thickness
            // into the simulation box, reproducing the archived layout.
            const auto half_height{ lattice.shape().parameters().z() / 2 };
            lattice.fill(none, shape::sheet(2_ratio * substrate_thickness).move_by(math::Axis::z, half_height));
            lattice.fill(Au, shape::sheet(2_ratio * substrate_thickness).move_by(math::Axis::z, -half_height));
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

        Lattice lattice{ cube<Bravais::cF>(Au, 2_ratio * (radius + padding)) };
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
                sphere.move_by(rng.position(lattice.unit_cell()).to<Displacement>());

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

            Lattice lattice{ cube<Bravais::cF>(chemistry::Element::Au, 2_ratio * (radius + padding)) };
            lattice.set_fill_function([=](Lattice& lattice, simulation::RandomEngine& rng) {
                lattice.set_label(junction ? "nanorod junction" : "nanorod");
                if (composition.size() == 1)
                    lattice.fill(composition.begin()->first);
                else
                    lattice.fill(rng, composition);

                // Use the actual box size rather than the archived metre-long cylinders.
                const auto axial_extent{ 2u * lattice.shape().parameters().z() };
                const auto rod{ shape::cylinder(radius, axial_extent.to<Length>()) };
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

    namespace
    {
        struct MonolayerDimensions
        {
            double spacing;
            double height;
        };

        MonolayerDimensions monolayer_dimensions(Indices orientation)
        {
            const auto divisor{ std::gcd(std::gcd(std::abs(orientation.x()),
                std::abs(orientation.y())), std::abs(orientation.z())) };
            if (divisor == 0)
                throw std::invalid_argument{ "Miller indices must not all be zero." };

            const auto hkl{ orientation / divisor };
            std::array components{ std::abs(static_cast<double>(hkl.x())),
                std::abs(static_cast<double>(hkl.y())), std::abs(static_cast<double>(hkl.z())) };
            std::ranges::sort(components);
            const auto [h,k,l]{ components };
            const double norm{ std::sqrt(h*h + k*k + l*l) };
            const auto cell{ UnitCell::conventional<Bravais::cF>(chemistry::Atom{ chemistry::Element::Au }) };
            const double a{ cell.parameters().x().value() };

            // FCC basis: all-odd reduced Miller indices have full interplanar
            // spacing; otherwise the atomic planes are half-spaced.
            const bool all_odd{ hkl.x()%2 != 0 and hkl.y()%2 != 0 and hkl.z()%2 != 0 };
            const double spacing{ a / (all_odd ? norm : 2*norm) };

            // The largest normal projection of an FCC nearest-neighbor bond
            // is a(h_max + h_mid)/(2 |hkl|). Retain exactly that many planes
            // on either side of the mobile plane.
            const double supporting_planes{ (k+l) / (all_odd ? 2.0 : 1.0) };
            return { spacing, (2*supporting_planes + 1)*spacing };
        }
    }

    double monolayer_spacing(Indices surface_orientation)
    {
        return monolayer_dimensions(surface_orientation).spacing;
    }

    Lattice monolayer(chemistry::Composition composition, Length side, Indices surface_orientation)
    {
        using enum chemistry::Element;
        if (side <= 0_nm)
            throw std::invalid_argument{ "Invalid monolayer composition or dimensions." };
        for (auto const& [element, quantity] : composition)
            if (quantity > 0 and element != Ag and element != Au and element != none)
                throw std::invalid_argument{ "Monolayer supports Ag, Au and vacancies." };

        UnitCell cell{ UnitCell::conventional<Bravais::cF>(chemistry::Atom{ Au }) };
        const auto [spacing, height]{ monolayer_dimensions(surface_orientation) };
        Lattice lattice{ cell, surface_orientation };
        const auto dimensions{ lattice.shape().parameters() };
        // Only lateral dimensions must remain integer supercell multiples.
        lattice.scale_shape(math::Vector<3>{
            std::ceil(side.value()/dimensions.x().value()),
            std::ceil(side.value()/dimensions.y().value()),
            height/dimensions.z().value()
        });
        lattice.set_periodic_boundaries(math::Axis::x | math::Axis::y);
        lattice.construct_sites();
        lattice.construct_neighbor_list();

        lattice.set_fill_function([=](Lattice& lattice, simulation::RandomEngine& rng) {
            lattice.set_label("monolayer on Au substrate");
            lattice.fill(Au);
            for (auto& site : lattice.sites())
            {
                if (is_monolayer_site(site, spacing))
                    site.set_element(lattice, rng.element(composition));
                else if (site.position().z().value() > spacing/2 + epsilon::distance.value())
                    site.set_element(lattice, none);
            }
        });
        return lattice;
    }
}
