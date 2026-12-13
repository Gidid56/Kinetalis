#include "pch.h"
#include <limits>
#include "setups.h"
#include "simulation/rng.h"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>

using namespace physics::unit::literals;

namespace studies::dealloying::setups
{
    using namespace lattice;

    namespace
    {
        void validate_solid_composition(chemistry::Composition const& composition)
        {
            if (std::abs(composition.solid_fraction().value() - 1.0) > 16 * std::numeric_limits<double>::epsilon())
                throw std::invalid_argument{ "Solid composition must be fully occupied." };
        }

        Specification cube(Length side)
        {
            using enum math::Axis;
            return {
                .unit_cell = fcc_unit_cell(),
                .scale = Parameters::all(side),
                .periodic_boundaries = x | y | z
            };
        }
    }

    Setup internal_cavity(physics::Fraction x0, Length side)
    {
        x0.validate();
        side.validate<physics::Domain::positive>();

        return { .geometry = cube(side), .initialize = [x0](SharedGeometry geometry, simulation::RNG& rng) {
            Elements crystal{ std::move(geometry) };
            using enum chemistry::Element;
            chemistry::Composition composition{ { Ag, physics::complement(x0) }, { Au, x0 } };
            crystal.set_label("bulk with vacancy");
            crystal.fill(rng, composition);
            crystal.set_element(crystal.geometry().has_positions()
                ? crystal.center_site().index() : Index{}, none);
            return crystal;
        } };
    }

    // A freestanding Ag-Au film supported by a pure Au base layer, with an
    // unoccupied region above it. Adapted from the archived slab construction.
    //
    // Only x and y are periodic. The nominal box dimensions are rounded up
    // to whole supercell periods during geometry construction, so the layer
    // positions are calculated from the actual resulting box height.
    Setup thin_film(
        physics::Fraction x0,
        Length side,
        Length box_height,
        Length substrate_thickness,
        MillerIndices surface_orientation,
        FillFunction composition_profile)
    {
        x0.validate();
        side.validate<physics::Domain::positive>();
        box_height.validate<physics::Domain::positive>();
        substrate_thickness.validate<physics::Domain::positive>();
        if (2 * substrate_thickness >= box_height)
            throw std::invalid_argument{ "Two surface layers must fit inside the box height." };

        using enum chemistry::Element;

        Specification specification{
            .unit_cell = fcc_unit_cell(),
            .orientation = surface_orientation,
            .scale = Parameters{ side, side, box_height },
            .periodic_boundaries = math::Axis::x | math::Axis::y
        };
        return { .geometry = std::move(specification), .initialize = [x0, substrate_thickness, composition_profile](
            SharedGeometry geometry, simulation::RNG& rng) {
            Elements crystal{ std::move(geometry) };
            chemistry::Composition alloy{ { Ag, physics::complement(x0) }, { Au, x0 } };
            crystal.set_label("Ag-Au thin film on Au substrate");
            crystal.fill(rng, alloy);
            if (composition_profile)
                composition_profile(crystal, rng);

            // At +/-half_height each sheet extends one substrate thickness
            // into the simulation box, reproducing the archived layout.
            const auto half_height{ crystal.geometry().shape().parameters().z() / 2 };
            crystal.fill(none, shape::sheet(2u * substrate_thickness).move_by(math::Axis::z, half_height));
            crystal.fill(Au, shape::sheet(2u * substrate_thickness).move_by(math::Axis::z, -half_height));
            return crystal;
        }, .initializer_geometry_storage = geometry::Storage::positions };
    }

    Setup nanoparticle(
        chemistry::Composition composition,
        lattice::Radius radius,
        Length padding,
        bool inverted,
        bool randomize_center)
    {
        using enum chemistry::Element;
        validate_solid_composition(composition);
        radius.validate<physics::Domain::positive>();
        padding.validate<physics::Domain::positive>();

        return { .geometry = cube(2u * (radius + padding)), .initialize = [=](SharedGeometry geometry, simulation::RNG& rng) {
            Elements crystal{ std::move(geometry) };
            crystal.set_label(inverted ? "nanopore" : "nanoparticle");

            // Pure phases need no random alloy sampling. In particular, the
            // pure-Au geometry scan retains its original random-center sequence.
            if (composition.size() == 1)
                crystal.fill(composition.begin()->first);
            else
                crystal.fill(rng, composition);

            auto sphere{ shape::sphere(radius) };
            if (randomize_center)
                sphere.move_by(rng.position(crystal.geometry().unit_cell()).to<Displacement>());

            // Remove the material inside the sphere for a pore, outside for a particle.
            crystal.fill(none, sphere, inverted);
            return crystal;
        }, .initializer_geometry_storage = geometry::Storage::positions };
    }

    namespace
    {
        Setup cylindrical_geometry(chemistry::Composition composition,
            lattice::Radius radius, Length padding, bool junction)
        {
            validate_solid_composition(composition);
            radius.validate<physics::Domain::positive>();
            padding.validate<physics::Domain::positive>();

            return { .geometry = cube(2u * (radius + padding)), .initialize = [=](SharedGeometry geometry, simulation::RNG& rng) {
                Elements crystal{ std::move(geometry) };
                crystal.set_label(junction ? "nanorod junction" : "nanorod");
                if (composition.size() == 1)
                    crystal.fill(composition.begin()->first);
                else
                    crystal.fill(rng, composition);

                // Use the actual box size rather than the archived metre-long cylinders.
                const auto axial_extent{ 2u * crystal.geometry().shape().parameters().z() };
                const auto rod{ shape::cylinder(radius, axial_extent) };
                if (not junction)
                {
                    crystal.fill(chemistry::Element::none, rod, false);
                    return crystal;
                }

                auto transverse{ rod };
                transverse.rotate(math::Axis::x, 90_deg);
                for (auto site : crystal.sites())
                    if (not rod.contains(site.position()) and not transverse.contains(site.position()))
                        crystal.set_element(site.index(), chemistry::Element::none);
                return crystal;
            }, .initializer_geometry_storage = geometry::Storage::positions };
        }
    }

    Setup nanorod(chemistry::Composition composition,
        lattice::Radius radius, Length padding)
    {
        return cylindrical_geometry(composition, radius, padding, false);
    }

    Setup nanorod_junction(chemistry::Composition composition,
        lattice::Radius radius, Length padding)
    {
        return cylindrical_geometry(composition, radius, padding, true);
    }

    namespace
    {
        struct MonolayerDimensions
        {
            Length spacing;
            Length height;
        };

        MonolayerDimensions monolayer_dimensions(MillerIndices orientation)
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
            const auto cell{ fcc_unit_cell() };
            const auto a{ cell.parameters().x() };

            // FCC basis: all-odd reduced Miller indices have full interplanar
            // spacing; otherwise the atomic planes are half-spaced.
            const bool all_odd{ hkl.x()%2 != 0 and hkl.y()%2 != 0 and hkl.z()%2 != 0 };
            const Length spacing{ a / Ratio{ all_odd ? norm : 2*norm } };

            // The largest normal projection of an FCC nearest-neighbor bond
            // is a(h_max + h_mid)/(2 |hkl|). Retain exactly that many planes
            // on either side of the mobile plane.
            const double supporting_planes{ (k+l) / (all_odd ? 2.0 : 1.0) };
            return { spacing, Ratio{ 2*supporting_planes + 1 } * spacing };
        }
    }

    Length monolayer_spacing(MillerIndices surface_orientation)
    {
        return monolayer_dimensions(surface_orientation).spacing;
    }

    Setup monolayer(chemistry::Composition composition, Length side, MillerIndices surface_orientation)
    {
        using enum chemistry::Element;
        side.validate<physics::Domain::positive>();
        for (auto const& [element, quantity] : composition)
            if (quantity > 0 and element != Ag and element != Au and element != none)
                throw std::invalid_argument{ "Monolayer supports Ag, Au and vacancies." };

        auto const cell{ fcc_unit_cell() };
        const auto [spacing, height]{ monolayer_dimensions(surface_orientation) };
        const auto dimensions{ cell.oriented_periodic_supercell(surface_orientation).parameters() };
        // Only lateral dimensions must remain integer supercell multiples.
        Specification specification{
            .unit_cell = cell,
            .orientation = surface_orientation,
            .scale = math::Vector<3>{
                physics::ceil(side / dimensions.x()).value(),
                physics::ceil(side / dimensions.y()).value(),
                (height / dimensions.z()).value()
            },
            .periodic_boundaries = math::Axis::x | math::Axis::y
        };
        return { .geometry = std::move(specification), .initialize = [composition, spacing](SharedGeometry geometry, simulation::RNG& rng) {
            Elements crystal{ std::move(geometry) };
            crystal.set_label("monolayer on Au substrate");
            crystal.fill(Au);
            for (auto site : crystal.sites())
            {
                if (is_monolayer_site(site, spacing))
                    crystal.set_element(site.index(), rng.element(composition));
                else if (site.position().z() - physics::quantity::Position{} >= monolayer_boundary(spacing))
                    crystal.set_element(site.index(), none);
            }
            return crystal;
        }, .initializer_geometry_storage = geometry::Storage::positions };
    }

    Setup internal_cavity(
        physics::Fraction x0,
        ElectricPotential potential,
        kmc::Temperature temperature,
        Length side,
        std::optional<kinetics::LinearBondBreaking::Modulation> modulation)
    {
        auto setup{ internal_cavity(x0, side) };

        auto& kinetics{ setup.model.kinetics() };
        kinetics.set_potential(potential)
            .set_temperature(temperature)
            .set_electrochemical_parameters(kinetics::rate_laws::erlebacher);

        if (modulation)
            kinetics.set_modulation(*modulation);
        setup.name = std::format("T = {:K};x_Au = {:.15g};E = {:V}", temperature, x0.value() * 100.0, potential);
        if (modulation)
            setup.name += std::format("{}_{}_{} = {}", magic_enum::enum_name(modulation->descriptor.event),
            modulation->descriptor.element, static_cast<unsigned>(modulation->descriptor.coordination),
            modulation->ratio);

        return setup;
    }

    Setup thin_film(
        physics::Fraction x0,
        ElectricPotential potential,
        kmc::Temperature temperature,
        Length side,
        Length box_height,
        Length substrate_thickness,
        MillerIndices surface_orientation)
    {
        auto setup{ thin_film(x0, side, box_height, substrate_thickness, surface_orientation) };

        setup.model.kinetics()
            .set_potential(potential)
            .set_temperature(temperature)
            .set_electrochemical_parameters(kinetics::rate_laws::tst);
        setup.name = std::format(
            "thin film; x_Au = {:.15g}; side = {:nm}; box height = {:nm}; "
            "Au substrate = {:nm}; orientation = ({},{},{}); T = {:K}; E = {:V}",
            x0.value() * 100.0, side, box_height, substrate_thickness,
            surface_orientation.x(), surface_orientation.y(), surface_orientation.z(),
            temperature, potential);
        return setup;
    }

    Setup nanoparticle(
        physics::Fraction x0,
        ElectricPotential potential,
        kmc::Temperature temperature,
        lattice::Radius radius,
        Length padding)
    {
        x0.validate();

        using enum chemistry::Element;
        auto setup{ nanoparticle(
            chemistry::Composition{ { Ag, physics::complement(x0) }, { Au, x0 } }, radius, padding) };

        setup.model.kinetics()
            .set_potential(potential)
            .set_temperature(temperature)
            .set_electrochemical_parameters(kinetics::rate_laws::erlebacher);

        setup.name = std::format(
            "nanoparticle; r = {:nm}; x_Au = {:.15g}; T = {:K}; E = {:V}",
            radius, x0.value() * 100.0, temperature, potential);
        return setup;
    }
}
