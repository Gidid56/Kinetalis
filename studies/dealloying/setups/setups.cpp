#include "pch.h"
#include "setups.h"
#include "dealloying/configurations/configurations.h"
#include <format>
#include <stdexcept>

namespace studies::dealloying::setups
{
    using namespace lattice;

    namespace
    {
        void apply_modulation(auto& model, kinetics::LinearBondBreaking::Modulation const& modulation)
        {
            if constexpr (requires { model.set_modulation(modulation); })
                model.set_modulation(modulation);
            else
                throw std::invalid_argument{ "Selected kinetic model does not support rate modulation." };
        }
    }

    Setup internal_cavity(
        chemistry::Composition::Quantity x0,
        ElectricPotential potential,
        kmc::Temperature temperature,
        Length side,
        std::optional<kinetics::LinearBondBreaking::Modulation> modulation)
    {
        Setup setup;

        setup.make_lattice = [x0, side] {
            return configurations::internal_cavity(x0, side);
        };

        auto& kinetics{ setup.model.kinetics() };
        kinetics.set_potential(potential)
            .set_temperature(temperature)
            .set_constants(kinetics::rate_laws::erlebacher);

        if (modulation)
            apply_modulation(kinetics, *modulation);
        setup.name = std::format("T = {:K};x_Au = {};E = {:V}", temperature, x0, potential);
        if (modulation)
            setup.name += std::format("{}_{}_{} = {}", enum_name(modulation->descriptor.event),
            modulation->descriptor.element, static_cast<unsigned>(modulation->descriptor.coordination),
            modulation->ratio);

        return setup;
    }

    Setup thin_film(
        chemistry::Composition::Quantity x0,
        ElectricPotential potential,
        kmc::Temperature temperature,
        Length side,
        Length box_height,
        Length substrate_thickness,
        Indices surface_orientation)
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

    Setup nanoparticle(
        chemistry::Composition::Quantity x0,
        ElectricPotential potential,
        kmc::Temperature temperature,
        physics::quantity::Radius radius,
        Length padding)
    {
        if (not std::isfinite(x0) or x0 < 0 or x0 > 100)
            throw std::invalid_argument{ "Nanoparticle Au content must be between 0 and 100." };

        Setup setup;
        setup.make_lattice = [=] {
            using enum chemistry::Element;
            return configurations::nanoparticle(
                chemistry::Composition{ { Ag, 100 - x0 }, { Au, x0 } }, radius, padding);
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
}
