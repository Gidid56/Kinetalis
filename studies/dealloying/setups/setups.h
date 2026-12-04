#pragma once
#include "dealloying/configurations/configurations.h"
#include "dealloying/model.h"

#include <format>
#include <optional>

namespace studies::dealloying::setups
{
    using namespace lattice;

    inline Setup internal_cavity(
        chemistry::Composition::Quantity x0,
        ElectricPotential potential,
        kmc::Temperature temperature = 300_K,
        Length side = 30_nm,
        std::optional<kinetics::LinearBondBreaking::Modulation> modulation = {})
    {
        Setup setup;

        setup.make_lattice = [x0, side] {
            return configurations::internal_cavity(x0, side);
        };

        auto& kinetics{ setup.model.kinetics() };
        kinetics.set_potential(potential)
            .set_temperature(temperature)
            .set_constants(kinetics::rate_laws::erlebacher);

        //if (modulation)
        //    kinetics.set_modulation(*modulation);
        setup.name = std::format("T = {:K};x_Au = {};E = {:V}", temperature, x0, potential);
        if (modulation)
            setup.name += std::format("{}_{}_{} = {}", enum_name(modulation->descriptor.event),
            modulation->descriptor.element, static_cast<unsigned>(modulation->descriptor.coordination),
            modulation->ratio);

        return setup;
    }

    inline Setup thin_film(
        chemistry::Composition::Quantity x0,
        ElectricPotential potential,
        kmc::Temperature temperature = 300_K,
        Length side = 60_nm,
        Length box_height = 90_nm,
        Length substrate_thickness = 7.5_nm,
        Indices surface_orientation = Indices::unit_z())
    {
        Setup setup;
        setup.make_lattice = [=] {
            return configurations::thin_film(x0, side, box_height, substrate_thickness, surface_orientation);
        };

        setup.model.kinetics()
            .set_potential(potential)
            .set_temperature(temperature)
            .set_constants(kinetics::rate_laws::tst);
        setup.name = std::format(
            "thin film; x_Au = {}; side = {:nm}; box height = {:nm}; "
            "Au substrate = {:nm}; orientation = ({},{},{}); T = {:K}; E = {:V}",
            x0, side, box_height, substrate_thickness,
            surface_orientation.x(), surface_orientation.y(), surface_orientation.z(),
            temperature, potential);
        return setup;
    }

    inline Setup nanoparticle(
        chemistry::Composition::Quantity x0,
        ElectricPotential potential,
        physics::quantity::Radius radius,
        kmc::Temperature temperature = 300_K,
        Length padding = 1_nm)
    {
        Setup setup;
        setup.make_lattice = [=] {
            return configurations::nanoparticle(x0, radius, padding);
        };

        setup.model.kinetics()
            .set_potential(potential)
            .set_temperature(temperature)
            .set_constants(kinetics::rate_laws::erlebacher);

        setup.name = std::format(
            "nanoparticle; r = {:nm}; x_Au = {}; T = {:K}; E = {:V}",
            radius, x0, temperature, potential);
        return setup;
    }

    inline Setup spherical_geometry(physics::quantity::Radius radius, bool inverted)
    {
        Setup setup;

        setup.make_lattice = [radius, inverted] {
            return configurations::spherical_geometry(2 * radius + 1_nm, radius, inverted);
        };
        setup.name = std::format("nano{};r = {:nm}", inverted ? "void" : "particle", radius);

        return setup;
    }

    inline Setup passivation_schematic(int layer)
    {
        Setup setup;

        setup.make_lattice = [layer] {
            return configurations::passivation_schematic(layer);
        };
        setup.name = std::format("schematic");
        setup.seed = simulation::RandomEngine::parse_seed("6cdcdd54-fb64f488-b620a9dc-c5bb7f71-cdff365b-3c80e0a6-b73997c2-274f505d");

        return setup;
    }
}
